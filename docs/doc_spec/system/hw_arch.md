如果说的是**典型离散 GPU：CPU 通过 PCIe 访问 GPU**，按硬件路径严格顺序，可以这样理解。

## 1. CPU 发起访问 GPU MMIO 寄存器

```text
CPU Core
  ↓
Load/Store Unit
  ↓
CPU MMU / TLB
  ↓
CPU Cache / Cache Coherency Fabric
  ↓
CPU Uncore / System Interconnect - BUS
  ↓
PCIe Root Complex - Bridge
  ↓
PCIe Link - BUS
  ↓
GPU PCIe Endpoint
  ↓
GPU BAR / Address Decode
  ↓
GPU Internal Interconnect / Fabric - BUS
  ↓
目标 GPU 硬件模块
  ↓
例如 Command Processor / MMU Register / Interrupt Controller / Engine Register
```

这里最重要的是：

**CPU 并不是直接执行一条 load/store 就碰到 GPU 内部寄存器。**

例如 CPU 执行：

```c
*(volatile uint32_t *)(gpu_bar_addr + offset) = value;
```

实际硬件路径大致就是：

```text
CPU load/store
→ CPU physical address
→ PCIe Root Complex
→ PCIe transaction
→ GPU PCIe endpoint
→ BAR decode
→ GPU internal register
```

Generally, the CPU controls the GPU through the GPU driver.

---

## 2. CPU 访问 GPU 显存 VRAM

如果 GPU 的 VRAM 通过 PCIe BAR 映射给 CPU，例如 Resizable BAR：

```text
CPU Core
↓
Load/Store Unit
↓
CPU MMU / TLB
↓
CPU Cache / Memory Attribute handling
↓
CPU Interconnect - BUS
↓
PCIe Root Complex - Bridge
↓
PCIe Link - BUS
↓
GPU PCIe Endpoint
↓
GPU BAR Decoder
↓
GPU Internal Fabric - BUS
↓
GPU Memory Controller
↓
GDDR / HBM Controller PHY
↓
VRAM
```

所以：

```text
CPU
→ PCIe
→ GPU
→ GPU Memory Controller
→ VRAM
```

不是：

```text
CPU → DRAM controller → GPU VRAM
```

CPU 自己的 DDR memory controller 通常**不管理 GPU 独立显存**。

cudaMalloc() returns a device pointer in the GPU virtual address space, not a CPU virtual address. Translation from device virtual address to VRAM physical address is handled by the GPU MMU (and by the IOMMU when accessing host memory), not by the CPU MMU.
For example, in `cudaMemcpy(dst, src, size, cudaMemcpyHostToDevice)`, the host pointer (`src`) is a CPU virtual address and the device pointer (`dst`) is a GPU virtual address. During DMA, GPU-side access to host memory is translated by the IOMMU, whose mappings are programmed by the OS/driver based on pinned host pages; these are IOMMU mappings (IOVA -> physical), firstly knows CPU MMU view VA->PA, construct IOMMU view VA->PA. The copy is performed by the GPU DMA engine. The `dst` pointer is in the GPU virtual address space and is not directly accessed by the CPU or translated by the CPU MMU.
---

# 3. CPU 给 GPU 提交 kernel / command

这是软件中最常见的一条路径。

CPU 通常不会一个寄存器一个寄存器地告诉 GPU：

> 执行第 1 条指令
> 执行第 2 条指令

而是先在内存里准备 command buffer，然后通知 GPU。

完整硬件顺序大致是：

```text
CPU Core
↓
CPU Cache
↓
CPU Memory Controller
↓
System DRAM
```

CPU 先在 system memory 中创建：

```text
Command Buffer
Descriptor
Kernel parameters
Queue
Ring Buffer
```

然后 CPU 写 GPU doorbell/MMIO：

```text
CPU Core
↓
CPU Load/Store Unit
↓
CPU MMU
↓
CPU Interconnect - BUS
↓
PCIe Root Complex - Bridge
↓
PCIe Link - BUS
↓
GPU PCIe Endpoint
↓
BAR / MMIO Decoder
↓
GPU Doorbell Register
↓
GPU Command Processor / Queue Controller
```

GPU 收到 doorbell 后：

```text
GPU Command Processor
↓
GPU MMU / IOMMU Translation
↓
PCIe DMA Engine / Memory Request Unit
↓
PCIe
↓
CPU System Memory
↓
读取 Command Buffer
```

然后：

```text
Command Processor
↓
Work Distributor / Scheduler - Firmware
↓
Shader Engine / GPC
↓
SM / CU
↓
Warp / Wave Scheduler
↓
Execution Units
```

因此 CPU 启动 GPU kernel 的核心路径可以压缩成：

```text
CPU
↓
写 system memory 中的 command queue
↓
PCIe Root Complex
↓
PCIe
↓
GPU PCIe Endpoint
↓
Doorbell / MMIO
↓
Command Processor
↓
GPU Scheduler
↓
SM / CU
↓
GPU execution units
```

---

# 4. GPU 反过来访问 CPU 内存

这条路径也很重要。

例如 GPU 做 DMA：

```text
GPU SM / DMA Engine
↓
GPU Load/Store Unit
↓
GPU MMU / TLB - Rout to IOMMU
↓
GPU Internal Fabric
↓
GPU PCIe Endpoint
↓
PCIe Link
↓
PCIe Root Complex
↓
IOMMU
↓
CPU System Interconnect
↓
Memory Controller
↓
DDR DRAM
```

也就是：

```text
GPU
→ GPU MMU(Rout to IOMMU)
→ PCIe
→ IOMMU
→ CPU Memory Controller
→ System RAM
```

这里的 **IOMMU** 很关键。

GPU 发出来的地址可能是：

```text
IOVA
```

IOMMU 将其翻译成：

```text
Physical Address
```

概念类似：

```text
CPU VA
→ CPU MMU
→ PA
```

而设备 DMA 是：

```text
GPU IOVA
→ IOMMU
→ PA
```

---

# 5. GPU 完成工作以后通知 CPU

另一条反方向路径是 interrupt：

```text
GPU Execution Engine
↓
GPU Completion Logic
↓
GPU Interrupt Controller
↓
GPU PCIe Endpoint
↓
PCIe MSI / MSI-X Message
↓
PCIe Link
↓
CPU PCIe Root Complex
↓
CPU Interrupt Controller
↓
APIC / GIC
↓
CPU Core
↓
Interrupt Handler
```

x86 系统可以近似：

```text
GPU
↓
MSI-X
↓
PCIe
↓
Root Complex
↓
I/O APIC / Local APIC
↓
CPU Core
```

现代 PCIe 设备通常使用 **MSI/MSI-X**，本质上可以理解为 GPU 通过 PCIe 发出一个特定的 memory-write 类型消息来触发 CPU interrupt。

---

# 因此，把 CPU ↔ GPU 所涉及的主要硬件模块完整列出来

按照层次：

```text
CPU Core
│
├─ Load/Store Unit
├─ CPU TLB
├─ CPU MMU
├─ L1/L2/L3 Cache
│
↓
CPU Coherent Interconnect / Uncore
│
├─ Memory Controller → DDR
│
└─ PCIe Root Complex
      ↓
    PCIe PHY
      ↓
================ PCIe ================
      ↓
    GPU PCIe PHY
      ↓
    GPU PCIe Endpoint
      ↓
    BAR / MMIO Decoder
      ↓
    GPU Internal Fabric
      │
      ├─ Command Processor
      ├─ Doorbell / Queue Controller
      ├─ DMA Engine
      ├─ GPU MMU / TLB
      ├─ Interrupt Controller
      ├─ Scheduler / Work Distributor
      │
      ├─ SM / CU
      │    ├─ Warp Scheduler
      │    ├─ Register File
      │    ├─ ALU / CUDA Core
      │    ├─ Tensor Core
      │    └─ Load/Store Unit
      │
      └─ GPU Memory Controller
            ↓
          GDDR / HBM PHY
            ↓
          VRAM
```

还有一个模块容易混淆：

```text
IOMMU
```

它通常位于 host SoC / chipset 一侧：

```text
GPU PCIe request
→ PCIe Root Complex
→ IOMMU
→ System Physical Memory
```

它主要管理的是**设备访问 host memory**的地址翻译和隔离。

---

## 你现在做 simulator 时，尤其应该把它抽象成这几层

真实硬件：

```text
CPU
→ PCIe Root Complex
→ PCIe
→ GPU PCIe Endpoint
→ BAR/MMIO
→ Command Processor
→ Scheduler
→ SM
→ GPU Memory System
```

但**语义级 GPU simulator**通常没必要逐层模拟 PCIe PHY、Root Complex 时序。

可以抽象成：

```text
CPU Runtime
↓
MMIO / Doorbell abstraction
↓
GPU Command Queue
↓
Command Processor model
↓
Grid / Block Scheduler
↓
Warp Scheduler
↓
PTX execution
↓
Register / Shared / Global Memory model
```

这也正好解释了为什么你在 ProtoGPU 里实现 CUDA runtime shim + command/kernel launch 语义，就已经跨过了真实硬件中 CPU→PCIe→GPU command processor 的那一整条链路。

# GPU access GPU internal memory units

可以，按“GPU 指令真正发起一次访问”的硬件路径来列，三类路径不一样。

### 1. GPU 访问 register

```text
Warp Scheduler
→ Instruction Dispatch
→ Execution Unit / Operand Collector
→ Register File
```

更细一点：

```text
SM
↓
Warp Scheduler
↓
Instruction Decode / Dispatch
↓
Operand Collector
↓
Register File
↓
ALU / FPU / Tensor Core / LSU
```

如果是读寄存器：

```text
Register File
→ Operand Collector
→ Execution Unit
```

如果是写回：

```text
Execution Unit
→ Writeback
→ Register File
```

这里**没有 GPU MMU、TLB、cache、memory controller**。

因为 register 是 SM 内部资源，访问的是寄存器编号，例如：

```text
R3, R7, R12
```

不是虚拟地址。

---

### 2. GPU 访问 shared memory

典型路径：

```text
Warp Scheduler
→ Instruction Dispatch
→ Load/Store Unit (LSU)
→ Shared Memory Address Generation
→ Shared Memory Bank Logic
→ Shared Memory Banks
```

更直观：

```text
SM
↓
Warp Scheduler
↓
LD/ST instruction
↓
Load/Store Unit
↓
Shared-memory address calculation
↓
Bank mapping / bank conflict logic
↓
Shared Memory Banks
↓
返回数据到 Register File
```

所以读 shared memory：

```text
Register operands
→ LSU
→ Shared memory banks
→ LSU
→ Register File
```

写 shared memory：

```text
Register File
→ LSU
→ Shared memory banks
```

这里通常也**不经过 GPU MMU**。

因为 shared memory 是一个 block-local / CTA-local 的片上地址空间，硬件直接把 shared-memory address 映射到 SM 内部的 shared-memory bank。

需要注意：

```text
shared memory
```

在很多 NVIDIA 架构上和 L1 cache 共享一部分物理 SRAM 资源，但逻辑上仍然是不同的访问路径和地址空间。

---

### 3. GPU 访问自己的 VRAM / global memory

这一条最长：

```text
Warp Scheduler
→ Instruction Dispatch
→ Load/Store Unit
→ Address Generation Unit
→ Memory Coalescer
→ GPU TLB
→ GPU MMU / Page Walker
→ L1 Data Cache
→ L2 Cache
→ GPU Interconnect / NoC
→ Memory Partition
→ Memory Controller
→ GDDR/HBM PHY
→ VRAM
```

可以记成：

```text
SM
↓
LSU
↓
Address Generation
↓
Coalescer
↓
TLB / MMU
↓
L1
↓
L2
↓
NoC
↓
Memory Controller
↓
VRAM
```

当然 cache hit 时不会走到底。

例如 L1 hit：

```text
LSU
→ L1
→ Register File
```

L1 miss、L2 hit：

```text
LSU
→ L1 miss
→ L2
→ Register File
```

L2 miss：

```text
LSU
→ L1
→ L2
→ Memory Controller
→ VRAM
→ L2
→ L1 / LSU
→ Register File
```

---

## 三者放在一起最清楚

```text
Register access
----------------
Warp Scheduler
→ Dispatch
→ Operand Collector
→ Register File
→ Execution Unit


Shared-memory access
--------------------
Warp Scheduler
→ Dispatch
→ LSU
→ Address Generation
→ Bank Mapping
→ Shared Memory Banks
→ Register File


Global/VRAM access
------------------
Warp Scheduler
→ Dispatch
→ LSU
→ Address Generation
→ Coalescer
→ TLB
→ GPU MMU
→ L1
→ L2
→ GPU NoC
→ Memory Controller
→ VRAM
```

所以从“离计算单元有多远”来看，可以粗略理解成：

```text
Register
   ↓
Shared Memory
   ↓
L1 Cache
   ↓
L2 Cache
   ↓
VRAM
```

而真正需要**虚拟地址翻译**的主要是 global/device memory 这一类地址访问：

```text
global VA
→ GPU TLB/MMU
→ physical memory
```

register 和 shared memory 本质上都属于 SM 内部资源，因此不是：

```text
VA → MMU → physical address
```

这种通用内存访问模型。
