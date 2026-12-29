# Hardware Virtualization

Hardware virtualization allows multiple guest operating systems to share one
physical machine while keeping their CPU state, memory, interrupts, and
devices isolated. The guest OS behaves as if it owns a machine, but selected
operations are intercepted or translated by the hypervisor and hardware
virtualization extensions.

## Hypervisor

The hypervisor, also called a virtual-machine monitor (VMM), owns the
physical resources and presents virtual resources to each guest:

- schedules virtual CPUs (vCPUs) onto physical CPU cores;
- creates and destroys guest physical-address spaces;
- maps guest physical memory to host physical memory and enforces isolation;
- virtualizes interrupt controllers, timers, clocks, and privileged CPU
	registers;
- controls access to PCIe devices, DMA, IOMMU domains, and MMIO ranges; and
- handles VM exits and emulates operations that cannot be executed directly.

The hypervisor is not necessarily entered for every guest instruction. Most
non-privileged instructions execute directly on a physical core. A VM exit
occurs for configured sensitive events such as privileged register access,
unsupported instructions, page faults, interrupt injection, device MMIO, or
explicit hypercalls.

## Sharing CPUs, Memory, and Devices

### CPUs

Each guest sees vCPUs. The hypervisor saves and restores guest CPU state and
assigns vCPUs to physical cores using time slicing, pinning, or another
scheduling policy. CPU virtualization extensions provide a guest execution
mode and a host/hypervisor mode, reducing the need for software instruction
emulation.

```text
Guest vCPU
-> virtual interrupt controller / virtual timer
-> hypervisor vCPU scheduler
-> physical CPU core
-> CPU pipeline, execution units, and caches
```

### Memory

Guest memory normally has two address translations:

```text
Guest virtual address (GVA)
-> guest OS page table
-> guest physical address (GPA)
-> hypervisor second-level page table (EPT/NPT)
-> host physical address (HPA)
-> memory controller
-> DRAM
```

The CPU TLB may cache combined guest-page-table and second-level mappings.
A guest page fault is handled by the guest OS when the GPA mapping is valid;
an EPT/NPT violation or missing second-level mapping is handled by the
hypervisor. The hypervisor must also manage permissions, dirty/accessed
tracking, memory overcommit, NUMA placement, and optional shared-memory
mechanisms.

### Peripheral Devices

Device virtualization has three common forms:

1. **Emulation:** the guest talks to a virtual device; the hypervisor or a
	 host service implements its registers and operations. This is flexible but
	 adds exits and data-copy overhead.
2. **Paravirtualization:** the guest uses a virtualization-aware interface,
	 such as virtio, with shared queues and notifications. This reduces emulated
	 register traffic while retaining strong isolation.
3. **Passthrough or partitioning:** a guest receives an assigned physical or
	 virtual function. IOMMU mappings isolate its DMA, while SR-IOV, mediated
	 devices, or hardware partitions divide device resources between guests.

For PCIe devices, the relevant path is:

```text
Guest driver
-> virtual PCI configuration / MMIO / DMA interface
-> hypervisor, VMM device model, or assigned device function
-> IOMMU translation and permission check
-> PCIe root complex / switch
-> device PCIe endpoint
```

The IOMMU is separate from the CPU MMU. It translates and protects device DMA
requests, commonly from an I/O virtual address (IOVA) to a host physical
address. A device must not be allowed to DMA to another guest's memory.

## GPU Virtualization

GPU virtualization can be implemented with different ownership boundaries:

- **GPU passthrough:** one guest receives the GPU or a PCIe virtual function;
	the guest driver controls the assigned device, subject to IOMMU isolation.
- **Mediated or time-sliced sharing:** a host GPU driver or VMM service
	multiplexes command queues, address spaces, and execution time between
	guests.
- **Hardware partitioning:** hardware partitions such as virtual functions or
	GPU instances provide separate resource and memory visibility. Exact names
	and guarantees are vendor-specific.

For a guest GPU allocation, the guest pointer is usually a guest-visible GPU
virtual address. Its translation may involve a guest GPU page table plus a
hypervisor or host-driver second stage, or the host may maintain the device
page tables on behalf of the guest. The implementation must state which
component owns GPU page-table programming; CPU EPT/NPT translation alone does
not automatically translate GPU memory accesses.

## Guest Instruction: Complete CPU Path

For an ordinary instruction executed by a process in one guest OS, the path is:

```text
Guest application
-> guest process / guest virtual address space
-> guest OS scheduler selects a vCPU
-> guest virtual CPU state
-> guest page-table walk: GVA -> GPA
-> second-level page-table walk: GPA -> HPA
-> CPU TLB and instruction cache
-> instruction fetch and decode
-> CPU execution unit
-> register file / cache / memory subsystem
-> retirement and guest architectural state
```

The hypervisor is not a hop in the steady-state path when the instruction is
permitted to run natively. If the instruction or event causes a VM exit, the
path becomes:

```text
Guest instruction or event
-> CPU VM-exit detection
-> save guest state in VM control structure
-> hypervisor entry point
-> inspect and emulate, inject, schedule, or deny the operation
-> update guest state
-> VM entry
-> resume guest vCPU
```

Examples include a guest write to a virtual device register, a guest access
to an unmapped GPA, or a privileged operation configured to exit. A normal
integer add, register move, or cache-resident load does not require a VM exit.

## Guest GPU Kernel Launch and Memory Access

A guest program that launches a GPU kernel crosses both the guest CPU path and
the virtual device path:

```text
Guest application / runtime
-> guest GPU driver
-> guest command buffer, descriptors, and queue
-> virtual PCIe/MMIO or paravirtual device interface
-> hypervisor or host GPU virtualization layer
-> assigned or multiplexed GPU command processor
-> work distributor / GPU scheduler
-> SM warp scheduler
-> instruction dispatch and execution units
```

For a global-memory instruction issued by that kernel:

```text
GPU virtual address visible to guest
-> guest/host GPU address-space translation as configured
-> GPU TLB / GPU MMU
-> L1 data cache
-> L2 cache and GPU internal fabric / NoC
-> memory partition
-> memory controller
-> VRAM / HBM
```

For GPU access to guest-owned system memory, the request additionally crosses
the device virtualization and IOMMU boundary:

```text
GPU DMA engine
-> assigned-device or mediated-device boundary
-> IOMMU IOVA translation and permission check
-> host memory controller
-> DRAM
```

The exact GPU path depends on passthrough, mediated sharing, and the GPU's
address-translation features. A document or simulator should record the guest
identity, vCPU or GPU context, address-space owner, IOMMU domain, device
assignment mode, and whether the operation caused a VM exit or asynchronous
completion event.

## Isolation and Completion

Correct virtualization requires isolation at every shared boundary:

- CPU privilege and vCPU state;
- guest-physical memory and second-level permissions;
- interrupt and timer injection;
- MMIO and PCIe configuration space;
- IOMMU DMA domains;
- GPU command queues, contexts, and page tables; and
- GPU VRAM partitions or allocation ownership.

Asynchronous device work usually completes through a descriptor or fence in
guest-visible memory, followed by an interrupt, eventfd, or virtual interrupt.
The hypervisor or host device layer validates that the completion belongs to
the correct guest before exposing it.

## Simulator Abstraction

A functional simulator does not need to model every VM-exit cycle, cache tag,
or PCIe PHY signal. It should preserve the architectural boundaries:

```text
Guest request
-> guest address translation
-> hypervisor second-level translation / permission check
-> virtual or assigned device
-> IOMMU DMA isolation
-> modeled hardware unit
-> guest-visible result, interrupt, or fault
```

Timing-oriented models can add VM-exit latency, vCPU scheduling, TLB misses,
IOMMU misses, queue contention, device partitioning, and interrupt delivery
latency. This keeps virtualization overhead visible without confusing the
guest's logical instruction semantics with the physical host implementation.