# HW ARCH of CPU/GPU System

## CPU/GPU Hardware Block Diagram

```mermaid
flowchart LR
    subgraph Host["Host CPU System"]
        CPU["CPU Cores"]
        HostMMU["Host MMU / TLB"]
        CPUCache["CPU Cache &\nInterconnect"]
        PCIRoot["PCIe Root\nComplex"]
        IOMMU["IOMMU"]
        RAM["System RAM"]
    end

    subgraph GPU["GPU Device"]
        PCIeEP["GPU PCIe\nEndpoint / BAR"]
        CmdProc["Command Processor /\nWork Distributor"]
        DMA["DMA Engine"]
        GMMU["GMMU /\nGPU MMU + TLB"]
        L2["L2 Cache"]
        MemCtrl["Memory\nController"]
        VRAM["VRAM / HBM"]

        subgraph SMArray["Streaming Multiprocessor Array"]
            SM0["SM 0"]
            SM1["SM 1"]
            SMN["SM N"]
        end
    end

    subgraph SM0Block["SM 0"]
        WarpSched["Warp Scheduler(s)"]
        Dispatch["Instruction Dispatch /\nIssue"]
        RegFile["Register File\non-SM, no MMU"]
        Cores["CUDA Cores /\nTensor Cores"]
        LSU["Load/Store Unit\n(LSU)"]
        Shared["Shared Memory\nbanked on-SM RAM"]
        L1D["L1 Data Cache"]
    end

    CPU <--> HostMMU
    HostMMU <--> CPUCache
    CPUCache <--> PCIRoot
    PCIRoot <--> IOMMU
    IOMMU <--> RAM

    PCIRoot <-->|PCIe Link| PCIeEP
    PCIeEP <--> CmdProc
    CmdProc <--> GMMU
    GMMU <--> L2
    L2 <-->|global memory path| MemCtrl
    MemCtrl <-->|global memory path| VRAM

    PCIeEP <--> DMA
    DMA <--> GMMU

    GMMU <--> SM0
    GMMU <--> SM1
    GMMU <--> SMN

    SM0 <--> WarpSched
    SM1 <--> WarpSched
    SMN <--> WarpSched

    WarpSched <--> Dispatch
    Dispatch <--> Cores
    Dispatch <--> RegFile
    WarpSched <--> RegFile
    WarpSched <--> L1D
    WarpSched <--> LSU
    WarpSched <--> Shared

    LSU <--> Shared
    LSU <--> Cores
    L1D <--> Cores
    RegFile <--> Cores
    Shared <--> Cores

    classDef host fill:#dfeaf7,stroke:#4d79a6,stroke-width:1px,color:#111;
    classDef gpu fill:#e9f7ef,stroke:#2e8b57,stroke-width:1px,color:#111;
    classDef sm fill:#fff3d6,stroke:#c58a00,stroke-width:1px,color:#111;

    class CPU,HostMMU,CPUCache,PCIRoot,IOMMU,RAM host;
    class PCIeEP,CmdProc,DMA,GMMU,L2,MemCtrl,VRAM,SM0,SM1,SMN gpu;
    class WarpSched,Dispatch,RegFile,Cores,LSU,Shared,L1D sm;
```

The block diagram shows a host CPU system on the left and a GPU device on the right, connected by a PCIe link. The CPU cores access the host memory hierarchy through the host MMU and CPU cache/interconnect, and PCIe traffic is routed through the root complex and IOMMU before reaching system RAM. On the GPU side, the PCIe endpoint connects to the command processor and DMA engine, which feed work and memory requests into the GPU MMU. The GPU MMU translates addresses and accesses the L2 cache, which is backed by the memory controller and VRAM/HBM.

The GPU compute fabric is a collection of streaming multiprocessors. Each SM contains a warp scheduler, instruction dispatch/issue logic, a register file, L1 data cache, load/store unit, shared memory, and CUDA/tensor cores. The scheduler decides which warps are ready, dispatches instructions, and coordinates access to the SM-local storage and execution resources.

### Key hardware relationships

- CPU memory path: CPU Cores -> Host MMU -> CPU Cache/Interconnect -> PCIe Root Complex -> IOMMU -> System RAM
- Host-to-GPU path: CPU Cores -> Host MMU -> PCIe Root Complex -> PCIe Link -> GPU PCIe Endpoint -> Command Processor -> GPU MMU
- GPU-to-host memory path: GPU DMA Engine -> GPU PCIe Endpoint -> PCIe Root Complex -> IOMMU -> System RAM
- GPU memory hierarchy: GPU MMU -> L2 Cache -> Memory Controller -> VRAM/HBM
- SM hierarchy: SM Array -> Warp Scheduler -> Instruction Dispatch -> Register File / L1 / Shared Memory / CUDA-Tensor Cores
- Execution model: warps are scheduled within each SM, then issued to local execution units and data path resources for computation and memory access