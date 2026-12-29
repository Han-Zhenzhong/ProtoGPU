# GPU-to-GPU Communication

GPU-to-GPU traffic has two different origins and should not be represented as
one direct connection between the two VRAM devices:

- **Peer memory access:** a source GPU's SM load/store unit issues a global
	memory request to an address owned by another GPU.
- **Copy or DMA transfer:** a source GPU's copy engine/DMA engine moves a
	programmed range between the two devices. The command processor, queue
	controller, and work distributor submit and track the operation, but the
	copy engine generates the memory requests.

## Direct Peer Link

When the platform provides a GPU interconnect or peer-to-peer fabric (for
example, a coherent or non-coherent accelerator link), the forward path is:

```text
Source GPU SM or copy/DMA engine
-> address generation and request formation
-> source GPU TLB / GPU MMU / page walker
-> source GPU L1 data cache (SM load/store requests only)
-> source GPU L2 cache and memory fabric / NoC
-> peer-routing and link interface
-> GPU-to-GPU link / fabric switch
-> destination GPU link interface and peer-routing logic
-> destination GPU MMU / TLB (when the protocol uses destination-side translation)
-> destination GPU L2 cache or memory fabric
-> destination memory partition
-> destination memory controller
-> destination VRAM / HBM
```

```mermaid
flowchart LR
	subgraph GPUA[Source GPU]
		AReq[SM load/store or copy/DMA engine]
		AGen[Address generation / request formation]
		ATrans[GPU TLB / MMU / page walker]
		AL1[L1 data cache<br/>SM requests only]
		AL2[L2 cache / internal NoC]
		AReq --> AGen --> ATrans --> AL1 --> AL2
	end

	subgraph LINK[Direct peer fabric]
		RouteA[Peer routing / link interface]
		Peer[GPU-to-GPU link or fabric switch]
		RouteB[Peer routing / destination link interface]
		RouteA --> Peer --> RouteB
	end

	subgraph GPUB[Destination GPU]
		BTrans[Destination MMU / TLB<br/>if required by protocol]
		BL2[L2 cache / internal NoC]
		Part[Memory partition]
		Ctrl[Memory controller]
		VRAM[VRAM / HBM]
		BTrans --> BL2 --> Part --> Ctrl --> VRAM
	end

	AL2 --> RouteA
	RouteB --> BTrans

	classDef source fill:#e8f1fb,stroke:#3973a8,color:#111;
	classDef transport fill:#fff1d6,stroke:#b97800,color:#111;
	classDef destination fill:#e8f6ed,stroke:#2e8754,color:#111;
	class AReq,AGen,ATrans,AL1,AL2 source;
	class RouteA,Peer,RouteB transport;
	class BTrans,BL2,Part,Ctrl,VRAM destination;
```

For a cacheable peer load, returned data follows the reverse path back to the
source L2, L1, load/store unit, and register file. A peer DMA write normally
bypasses the source L1 and may bypass or invalidate destination caches,
depending on the link and coherence protocol.

### Virtual-Memory Rule

The usual direct-link interpretation is:

```text
Source GPU virtual address
-> source GPU page table / TLB / MMU
-> peer physical address or fabric address
-> destination GPU memory fabric
-> destination VRAM
```

Unified virtual addressing means that software can use one pointer model; it
does not by itself mean that both GPUs share one page table. The source GPU
must have a peer mapping for the destination allocation. In the common case,
the destination GPU's VM is not run a second time. Destination-side
translation is used only when the peer protocol explicitly supports remote
virtual addresses, shared page tables, address-space identifiers, ATS/SVA, or
an equivalent mechanism.

## PCIe-Routed Peer Transfer

If no direct GPU fabric is available, peer traffic is routed through the host
PCIe topology. The path is then:

```text
Source GPU SM or copy/DMA engine
-> source GPU TLB / GPU MMU
-> source GPU L2 / internal fabric
-> source GPU PCIe endpoint and transaction layer
-> PCIe link
-> PCIe root complex or PCIe switch
-> destination GPU PCIe link and endpoint
-> destination BAR / peer-window decoder
-> destination GPU internal fabric
-> destination memory controller
-> destination VRAM / HBM
```

```mermaid
flowchart LR
	subgraph GPUA[Source GPU]
		AReq[SM load/store or copy/DMA engine]
		ATrans[GPU TLB / MMU]
		AL2[L2 cache / internal fabric]
		AEP[PCIe endpoint / transaction layer]
		AReq --> ATrans --> AL2 --> AEP
	end

	subgraph PCIE[Host PCIe topology]
		LinkA[PCIe link]
		Root[PCIe root complex<br/>or PCIe switch]
		LinkB[PCIe link]
		LinkA --> Root --> LinkB
	end

	subgraph GPUB[Destination GPU]
		BEP[PCIe endpoint]
		BAR[BAR / peer-window decoder]
		BFabric[Internal fabric]
		Ctrl[Memory controller]
		VRAM[VRAM / HBM]
		BEP --> BAR --> BFabric --> Ctrl --> VRAM
	end

	AEP --> LinkA
	LinkB --> BEP

	classDef source fill:#e8f1fb,stroke:#3973a8,color:#111;
	classDef transport fill:#f3e7f7,stroke:#80519a,color:#111;
	classDef destination fill:#e8f6ed,stroke:#2e8754,color:#111;
	class AReq,ATrans,AL2,AEP source;
	class LinkA,Root,LinkB transport;
	class BEP,BAR,BFabric,Ctrl,VRAM destination;
```

The host CPU, system DRAM, and IOMMU are not necessarily data-path hops for a
PCIe peer transaction. They participate when the platform routes the transfer
through host memory, when the IOMMU translates or validates the request, or
when software programs the peer BAR/window. A host-staged copy instead has
two complete DMA legs:

```text
Source GPU -> GPU PCIe endpoint -> PCIe root complex -> IOMMU -> system RAM
System RAM -> IOMMU -> PCIe root complex -> destination GPU PCIe endpoint -> destination GPU MMU -> destination VRAM
```

### Virtual-Memory Rule

For a normal PCIe peer transaction, the PCIe packet carries an address in the
PCIe address space, not a destination GPU virtual address:

```text
Source GPU virtual address
-> source GPU page table / TLB / MMU
-> PCIe peer address or destination BAR aperture
-> PCIe root complex / switch
-> destination PCIe endpoint
-> BAR / peer-window decoder
-> destination GPU memory fabric
-> destination VRAM
```

Therefore, the destination GPU's normal VM is usually **not** applied to a
direct PCIe peer access. The destination endpoint decodes the peer address
and routes it to VRAM. The IOMMU may validate or translate the transaction,
depending on platform configuration, but it is not the destination GPU MMU.

There are two important exceptions:

- A platform may implement PCIe ATS, PASID, SVA, or a vendor-specific
	translation protocol. In that case, device or IOMMU translation can be part
	of the request, but this must be modeled explicitly.
- A copy engine can be programmed with an IOVA or physical address rather than
	a source GPU virtual address. In that case, source GPU VM translation may be
	bypassed, while IOMMU translation can still apply.

For a host-staged copy, each GPU uses its own local address translation for
the local allocation, while the host-memory leg uses the IOMMU as applicable:

```text
GPU A local VA -> GPU A MMU -> GPU A VRAM
GPU A DMA -> IOMMU -> system RAM
system RAM -> IOMMU -> GPU B DMA -> GPU B MMU or local DMA address path -> GPU B VRAM
```

## Units That Must Be Accounted For

The complete implementation path includes these ownership boundaries:

1. **Submission and control:** command processor, queue/ring controller,
	 doorbell/MMIO interface, work distributor, and copy/DMA engine.
2. **Source request generation:** SM warp scheduler, instruction dispatch,
	 load/store unit, address-generation unit, and memory coalescer for SM
	 accesses; the copy engine for DMA accesses.
3. **Address translation and protection:** GPU TLB, GPU MMU, page walker,
	 peer virtual-address or BAR-window mapping, and IOMMU when the platform
	 requires it.
4. **Data movement:** L1 data cache where applicable, L2 cache, GPU internal
	 fabric/NoC, peer-routing logic, link protocol and physical link, and the
	 destination ingress interface.
5. **Destination memory:** destination L2 policy, memory partition, memory
	 controller, DRAM/HBM PHY, and VRAM/HBM.
6. **Ordering and completion:** request/response credits, replay and retry,
	 access permissions, cache flush or invalidation rules, fences, DMA
	 completion records, interrupts, and error reporting.

Register files, shared memory, and tensor/compute cores are not data-path
hops for a peer transfer unless a kernel explicitly loads the data into those
resources before communicating it.

## Simulator Abstraction

At functional simulation level, the path can be represented as:

```text
GPU A request
-> address-space and permission check
-> peer transport model (direct fabric or PCIe)
-> GPU B address-space and permission check
-> GPU B VRAM
-> completion / visibility event
```

The simulator should retain the transport choice, source and destination GPU,
request type (SM load/store or DMA), byte range, ordering/fence state, and
completion status even when it does not model PHY-level timing. This keeps
peer access distinct from host-staged copies and leaves room for link latency,
bandwidth, contention, and fault injection models.
