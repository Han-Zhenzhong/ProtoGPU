# Simulator Architecture

## General Concept

A simulator is a model of a system that tries to reproduce its behavior without building the full physical implementation. In computer architecture, a simulator normally captures the major functional flow of the target system: how commands are issued, how state is updated, how resources are scheduled, how memory is accessed, and how instructions produce results.

At a high level, most simulators follow the same pattern:

- Input is provided by the user or by a higher-level runtime
- The model interprets instructions, commands, or events
- The simulator updates internal state and resource usage
- It exposes outputs such as execution results, timing, or status

For GPU simulators specifically, this usually means modeling the path from host submission to device execution:

- host runtime submits work
- command interface receives the request
- work is mapped to blocks and warps
- warp scheduler selects runnable warps
- execution units operate on registers, memory, and shared state
- final state is updated in the modeled memory system

## Common Components in Simulators

```mermaid
flowchart TD
    A[Input / Workload] --> B[Frontend / Command Interface]
    B --> C[Scheduler]
    C --> D[Execution Engine]
    D --> E[Memory Model]
    E --> F[State Update]
    F --> G[Outputs / Metrics]
```

## Why Simulators Exist

Simulators are used because it is often cheaper, faster, and safer to study a system through a model than through real hardware. They let researchers and engineers:

- test new designs before building hardware
- evaluate instruction semantics and behavior
- inspect resource usage, bottlenecks, and scheduling decisions
- compare architectures under different workloads

## General Design Principle

Most simulators separate the system into a few conceptual layers:

- front-end: receives inputs and commands
- scheduling layer: decides what runs and when
- execution layer: performs the actual operations
- memory layer: handles data movement and storage
- state/output layer: records results, statistics, or traces

This is the general idea behind architecture simulators: they model behavior at the abstraction level needed for analysis, not necessarily every physical detail of the hardware.

## Summary

The common concept behind all simulators is to abstract the target system into a manageable model of behavior. For GPUs, this usually means representing the command flow, scheduling, execution, and memory system in a way that is accurate enough to study design choices without needing the real hardware.

# How CPU, GPU, and Device are Simulated

In most architecture simulators, the CPU, GPU, and device are not simulated as exact physical hardware copies. Instead, each is modeled at the abstraction level needed for behavior analysis.

## CPU simulation

A CPU is typically simulated as a logical execution pipeline with:

- instruction fetch and decode
- register state and control state
- execution units for arithmetic, memory, control, and branch logic
- memory access simulation through caches and main memory

The CPU model may be functional-only, cycle-approximate, or detailed depending on the simulator. Functional simulation focuses on whether the correct instruction behavior occurs; timing simulation adds scheduling and latency effects.

```
### CPU registers
CPU registers are the fast, internal storage locations inside the processor core. They are the CPU's immediate work area: values are read from registers, processed by execution units, and written back to registers as instructions execute. Because they are located inside the core, they are much faster than main memory and are used heavily for active computation.

Typical register groups include:

- general-purpose registers for arithmetic and temporary data
- special-purpose registers such as the program counter, stack pointer, and function return value register
- condition or flag registers for branch and comparison results
- floating-point or vector registers for non-integer or SIMD-style data

In a simulator, registers are usually represented as a structured state table keyed by name or index. The simulator updates them as instructions are executed, and this state is essential to modeling correct instruction behavior.

### register state and control state
Register state means the values held in the architectural registers of the CPU, such as general-purpose registers, program counter, flags, and other state that instructions read or write. In a simulator, this is usually modeled as a set of named registers and their current values. For example, when an instruction adds two numbers, the simulator reads operand values from the register file, performs the operation, and writes the result back into a destination register.

Control state means the processor state that determines what the CPU should do next. This includes the program counter, instruction pointer, branch status, pipeline control information, and flags that reflect execution conditions. It also includes bookkeeping such as whether the current instruction is a branch, a memory access, or a write-back step. In a simulator, control state is the logic that decides the next instruction, the next execution stage, and whether hazards or branch conditions change the flow.

### control unit
The control unit in a CPU is the part that decides what the processor does next. It reads the current instruction, determines which operation it represents, identifies the required operands and resources, and orchestrates the flow of data between the instruction fetch, decode, execution, memory, and write-back stages. In a simulator, the control unit is usually modeled as the logic that handles:

- instruction sequencing and program counter updates
- branch and jump decisions
- hazard detection and dependency tracking
- decoding of opcodes into execution actions
- control signals for selecting the correct functional unit or memory path

In other words, the control unit is the “decision-maker” of the CPU: it does not perform the arithmetic itself, but it decides when and how the arithmetic, memory, and branch logic should run. A simulator models this behavior by tracking the instruction stream and updating the processor state according to the control flow and resource constraints.
```

## GPU simulation

A GPU is usually modeled as a parallel execution system with:

- command or kernel launch input
- grid and block organization
- warp formation and scheduling
- SIMT instruction execution across threads
- register, shared-memory, and global-memory behavior
- local cache and memory hierarchy modeling

The key idea is that GPU simulation models parallel execution at the warp or thread-group level rather than reproducing every transistor or cycle of the silicon implementation.

The GPU simulator interface depends on the integration point chosen for the system. If the project uses the official runtime to call the simulator directly, the runtime may invoke a simulator bridge before or instead of the normal driver path. If the official driver is used, then the natural integration point is the driver-side register access or command submission path or DMA copy, where MMIO/register operations or command packets or DMA copy are routed into the simulator. In both cases, the simulator should sit at the boundary where host-side control reaches the device model, rather than being embedded deep inside the execution pipeline itself.

## Device simulation

A device model represents the external hardware-visible system that the host interacts with. This usually includes:

- command queues or queues of work items
- MMIO, control registers, or doorbells
- DMA or transfer paths
- memory controllers and device memory
- device-side scheduling and execution resources

In other words, the device model captures the software-visible interface and behavior of the accelerator, even if the exact physical implementation details are abstracted away.

## Common modeling strategy

Most simulators use a layered decomposition:

```mermaid
flowchart TD
    A[Host / CPU side] --> B[Device Interface]
    B --> C[Command / Work Dispatch]
    C --> D[Scheduler]
    D --> E[Execution Engine]
    E --> F[Memory Model]
    F --> G[State and Results]
```

This means CPU, GPU, and device are usually simulated by modeling their interaction and state transitions, not by literally reproducing the entire hardware stack.

This approach is practical because it gives accurate behavioral insight while keeping the simulator understandable, extensible, and fast enough for research and validation.

# How register access enters the device model

In a simulator, register access usually enters the device model through the same software-visible interface that a real host would use. The host CPU, runtime, or driver does not directly mutate the GPU execution pipeline; instead, it writes to modeled control registers, MMIO space, command queues, or doorbells through a device interface layer.

At a high level, the flow is:

- the host issues a read or write to a device register
- the simulator receives this as a modeled MMIO or command event
- the device interface decodes the access and updates the device register file or control state
- the scheduler or execution engine observes the new state and reacts accordingly

This means the device model is usually driven by an event boundary, not by arbitrary internal mutation. A register write may change queue pointers, launch state, execution mode, memory configuration, status bits, or interrupt state. Once that modeled register state changes, the rest of the simulator updates its scheduling and execution behavior.

```mermaid
flowchart LR
    A[Host / Runtime / Driver] --> B[Device Interface]
    B --> C[MMIO / Register Access]
    C --> D[Device Register State]
    D --> E[Scheduler / Execution Model]
    E --> F[Memory and Result State]
```

In other words, register access is not a random side effect in the simulator; it is the entry point that moves the system from host control into the modeled device state machine. This is the natural place to intercept behavior when studying command submission, device configuration, DMA setup, or kernel launch semantics.

A good simulator design keeps this boundary explicit: host-side code generates requests, the device interface translates them into register-level state changes, and the device model responds according to the same architectural rules that the real hardware would follow.

In practice, the simulated bus often maintains a mapping table from register address to the corresponding device C-model callback function. This lets each register access be routed to the correct modeled device behavior without requiring the host code to know the internal implementation details of the device model.

# How memory is simulated

Memory is simulated as a modeled storage system that tracks values, addresses, timing, and access semantics without requiring a real physical memory device. In most simulators, memory is not just a raw array; it is a stateful component that participates in instruction execution, data movement, cache behavior, and device communication.

A common memory model includes:

- address space organization, such as global memory, local memory, shared memory, and registers
- read and write operations that update modeled state
- latency and bandwidth effects, when timing is being modeled
- coherence or ordering rules, depending on the simulator abstraction level
- data movement between host memory, device memory, and cache-like structures

In a functional simulator, memory may be represented as a simple map from address to value. In a more detailed simulator, memory may include multiple levels of hierarchy, such as L1 cache, L2 cache, shared memory, and device DRAM/HBM. The simulator then updates these structures as instructions or DMA operations access them.

```mermaid
flowchart TD
    A[Instruction / Command] --> B[Load / Store Request]
    B --> C[Memory Map / Address Translation]
    C --> D[Cache or Shared Memory]
    D --> E[Device Memory / Main Memory]
    E --> F[Updated State and Timing]
```

For GPU simulators, memory simulation is especially important because execution depends on the interaction between thread-local registers, shared memory, and global memory. A memory access may trigger a read from a buffer, a write into a shared region, a cache hit or miss, or a transfer across the host-device boundary. The simulator captures these effects by updating the modeled memory state and propagating the result back to the execution logic.

In short, memory is simulated by representing the memory system as a set of addressable state containers and modeling how load, store, and transfer operations change that state. This is what allows the simulator to reason about correctness, data flow, and latency without requiring real hardware memory.

In practice, when a load or store accesses a guest address, the simulator translates that guest address into the corresponding host-side address of the modeled memory object before performing the read or write. This address translation keeps the simulated machine state isolated from the host machine while preserving the semantics of the guest memory system.

If the operating system enables an MMU, the MMU should also be modeled in the simulator. In that case, virtual addresses are translated to physical addresses through the same architectural mapping logic that the guest system would use, and memory accesses are checked against that translation layer before they reach the underlying storage model.

# How virtual time moves forward

Virtual time in a simulator is not wall-clock time; it is an abstract timeline used to represent the progress of the modeled system. It advances according to the simulator’s chosen abstraction level: for a purely functional simulator, time may jump from one event to the next; for a cycle-accurate or timing-oriented simulator, it advances in discrete ticks, cycles, or scheduled event slots.

The usual mechanism is:

- the simulator maintains a current time or cycle count
- an event, instruction, or state transition is scheduled
- the simulator processes the earliest runnable event
- the time is advanced to the next scheduled point
- the system state is updated according to the modeled latency and resource behavior

In other words, virtual time moves forward by event progression rather than by the actual passage of real CPU time. A load instruction may consume a few modeled cycles, a memory access may take a latency value, and a warp scheduler may release a new instruction only after the previous one completes. The simulator keeps these events ordered and increments the logical time accordingly.

```mermaid
flowchart LR
    A[Current Virtual Time] --> B[Process Next Event]
    B --> C[Update State / Latency]
    C --> D[Schedule Next Event]
    D --> E[Advance Time]
```

This is why simulators can model large systems efficiently: they do not wait for real time to pass, they advance a logical timeline that reflects the architecture’s behavior. In a timing model, the advance may be cycle-based; in a functional model, it may simply reflect the order of execution. Both approaches are valid, as long as the simulator keeps the state transitions consistent with the abstraction level it is trying to capture.

# How multi-core simulation works

Multi-core simulation is usually modeled by creating one logical core state machine per core and then letting those cores advance under a shared scheduling or synchronization policy. Each core keeps its own architectural state, such as its register file, program counter, pipeline status, and local control state, while the simulator also represents shared resources such as memory, caches, buses, interrupts, and global timing.

At a high level, the model often does this:

- instantiate one core object or state record per CPU core
- track independent instruction streams for each core
- maintain a shared memory model or shared address space
- schedule runnable work according to event ordering or cycle time
- enforce ordering or contention rules when cores access shared resources

This means the simulator does not simulate “one big CPU” with one giant state register file. Instead, it simulates several cooperating execution contexts that can run in parallel, interleave, or contend for resources depending on the level of detail being modeled.

```mermaid
flowchart TD
    A[Core 0 State] --> C[Shared Memory / Interconnect]
    B[Core 1 State] --> C
    C --> D[Shared Scheduler / Synchronization]
    D --> E[Next Event / Next Cycle]
```

There are two common approaches:

- functional multi-core simulation: each core runs independently and the simulator tracks the resulting state transitions, without modeling every cycle in detail
- timing or cycle-accurate multi-core simulation: each core advances under a common time base, and the simulator accounts for contention, stalls, cache effects, and interconnect latency

In both cases, the key idea is that multi-core simulation is mainly a coordination problem. The simulator must decide when each core runs, how they interact through shared memory or interconnects, and how conflicts are resolved. That coordination is what makes the system look like a true multicore machine rather than several independent single-core models running in isolation.

In practice, cores interact through a shared address space, a shared interconnect, or both. A memory access from one core may update shared state that another core later reads, so the simulator must model visibility, ordering, and contention. If the architecture has a bus, crossbar, cache hierarchy, or coherence protocol, the simulator usually represents those as shared components that receive requests from all cores and decide how they are serialized or delayed. This is the layer where true multicore behavior emerges: each core may execute independently, but the final result depends on how their accesses are coordinated.

## L1 cache: shared or per-core?

In a multicore simulator, the usual choice is to model L1 cache as per-core unless the architecture explicitly defines a shared L1. The reason is that L1 is typically closest to the execution core, so it is often private to that core and used to hold the most recently accessed data for that thread or execution context.

A per-core L1 model means:

- each core has its own cache state and metadata
- hits and misses are tracked independently per core
- coherence is enforced at the next shared level, such as L2 or a common interconnect
- contention and sharing behavior are modeled at the higher-level memory hierarchy

A shared L1 model is also possible, but it changes the semantics substantially. If L1 is shared, then multiple cores contend for the same cache state, which introduces more complex coherence, invalidation, and occupancy behavior. In practice, designers choose the model that matches the target architecture: private L1 is common in many multicore systems, while a shared L1 is more specific and usually requires a stronger coherence policy.

For simulation purposes, the important point is not just whether there is one cache or many; it is whether the cache is private to one core or shared across cores. That decision determines how the simulator handles miss penalties, coherence traffic, and the ordering of memory accesses across cores.

In a multicore cache design, the usual model is that there is one L1 cache instance per core, while the shared memory or L2 cache acts as the coherence point. This means the same data may exist in multiple L1 caches at the same time. If one core writes to a cache line, the simulator must invalidate or update the other cores’ copies before they are reused; otherwise, stale data would be read from the wrong cache state. In other words, shared data is coherent only if the simulator tracks cache-line ownership and marks stale entries invalid when a write occurs elsewhere.

A common implementation strategy is:

- each core keeps a private L1 cache state
- the shared memory or L2 cache tracks the canonical copy of the data
- a write by one core triggers invalidation or update messages to other L1 caches
- any later access by another core causes a reload or refill from the shared level

This is the basic coherence rule behind multicore simulation: the same logical memory location may be cached in multiple places, but a write by one core must invalidate or refresh the copies seen by the others. Without this rule, the simulator would incorrectly model a system with inconsistent memory state across cores.

# How interrupt simulation works

Interrupts are usually simulated as a special form of asynchronous event that can interrupt the normal flow of execution at a controlled point. In a simulator, an interrupt is not just a flag in a register; it is an event that changes the control state of the model and may cause a context switch, a trap, or a service routine to be scheduled.

A typical interrupt model includes:

- an interrupt source, such as a device, timer, DMA engine, or external signal
- an interrupt pending state, which records whether the request is waiting to be serviced
- a priority or masking policy, which decides whether the interrupt can preempt the current work
- an entry point such as an exception vector or handler address
- a return path that resumes the previous execution context after service

At a high level, the simulation flow is:

- an external or internal event raises an interrupt condition
- the simulator records the interrupt as pending or active
- the scheduler or control logic checks whether the current instruction can be interrupted
- the model saves the current state, jumps to the handler, and resumes later when the service completes

```mermaid
flowchart LR
    A[Event / Device Signal] --> B[Raise Interrupt]
    B --> C[Pending Interrupt State]
    C --> D[Control Unit Checks Priority]
    D --> E[Save Context / Jump to Handler]
    E --> F[Resume Previous Flow]
```

This means interrupt simulation is typically event-driven. The simulator does not need to model every transistor transition in the hardware; it only needs to model the architectural effect: an interrupt arrives, the processor state is saved, the handler runs, and execution resumes afterward. For timing-aware simulation, the model may also add latency and scheduling cost to the interrupt entry and exit path, but the conceptual logic remains the same.

# How to trade off simulation accuracy and speed?

The central design choice in any simulator is the abstraction level. A more detailed model usually produces more faithful timing and hardware behavior, but it also costs more compute, memory, and engineering effort. A faster model is easier to run at scale, but it may hide important effects such as contention, cache misses, coherence traffic, or scheduling delay.

The practical question is not whether a simulator should be accurate or fast, but how much fidelity is required to answer the question being asked.

## Accuracy levels

Most architecture simulators fall on a spectrum:

- functional simulation: models the program behavior and state transitions, but not detailed timing or microarchitectural effects
- cycle-approximate simulation: tracks execution order and approximate per-cycle behavior
- detailed timing simulation: models pipeline stages, contention, memory latency, and scheduler interactions more closely
- full microarchitectural simulation: attempts to reproduce nearly all hardware-visible behavior, often at much higher cost

A functional simulator is usually the fastest and easiest to build. It is useful for checking ISA behavior, program correctness, and dataflow validity. A cycle-approximate or detailed timing model is slower, but it can answer questions about throughput, latency, bottlenecks, and resource starvation.

## Practical strategy

A good simulator usually layers the abstraction intentionally:

- keep the host-device interface and execution semantics accurate
- model the parts that matter for the current experiment
- simplify or abstract parts that are irrelevant to the target question
- expose tuning knobs rather than fixing one fidelity level forever

For example, if the goal is to study kernel scheduling or memory pressure, the simulator may need a realistic queue, warp scheduler, and memory latency model. If the goal is to validate instruction semantics or compiler output, a simpler functional model may be enough.

## Typical tradeoff decisions

- register and instruction semantics: usually modeled precisely, because incorrect behavior breaks program correctness
- scheduler and contention: modeled in more detail when throughput and fairness matter
- cache and memory hierarchy: kept at a useful level of fidelity when studying memory bottlenecks or coherence
- peripheral device behavior: sometimes simplified to avoid modeling every hardware detail unnecessarily
- timing granularity: chosen to be as coarse as possible while still exposing the effects being studied

## A common rule of thumb

The simulator should be detailed enough to expose the effects being studied, but no more detailed than necessary.

This leads to a practical design loop:

- start with a minimal model for correctness and debugging
- add timing or resource detail where the bottleneck appears
- validate against expected behavior or reference traces
- keep the fast path for broader exploration and the detailed path for targeted analysis

```mermaid
flowchart LR
    A[Question to answer] --> B[Choose abstraction level]
    B --> C[Model only critical effects]
    C --> D[Run fast exploration]
    C --> E[Add timing/detail when needed]
    D --> F[Analyze results]
    E --> F
```

## Summary

Simulation accuracy and speed are controlled by the amount of state, timing detail, and resource interaction included in the model. The best design is usually a layered simulator that keeps the software-visible semantics correct while adding only enough microarchitectural detail to study the behavior of interest. This allows the project to explore design space efficiently without paying the full cost of a highly detailed hardware model for every experiment.

# How to verify simulator correctness?

Simulator correctness is usually validated in layers. A simulator is not considered correct just because it runs; it must also match the expected functional behavior, state transitions, and scheduling effects that the modeled architecture is supposed to produce.

## Core idea

Correctness verification answers a simple question: does the simulator produce the same behavior that the target system would produce for the same inputs, at the chosen abstraction level?

This usually means checking several kinds of properties:

- functional correctness: the simulator produces the right output state and control flow
- state consistency: registers, memory, queues, and control state remain coherent
- timing validity: event order and latency match the intended model
- edge-case behavior: exceptions, interrupts, misaligned access, and corner-case instructions are handled correctly

## Common validation methods

A practical verification strategy normally combines several checks:

- unit tests for specific instruction or register behaviors
- golden-reference tests for expected outputs under known inputs
- differential checks against a simpler, trusted model or a reference implementation
- trace-based validation to compare event order and state changes over time
- regression tests for previously discovered bugs or architecture changes

For GPU simulators, this often means validating both the logical result of a kernel and the modeled execution sequence: which warp ran first, which memory access happened when, and whether the state transitions match the intended ordering.

## Important correctness dimensions

### Functional correctness

The simulator must implement the architectural semantics correctly. If an instruction loads data, stores data, branches, or updates flags, the resulting state must match the expected machine behavior.

### Structural consistency

The internal state must remain coherent across the modeled system: registers must reflect the current instruction stream, memory content must match writes and loads, and queued work must be valid and ordered.

### Timing realism

If the simulator is timing-aware, the ordering and delay of events must be consistent with the model. A correct timing simulator is not just fast; it must also respect the intended resource constraints and dependencies.

### Regression and coverage

Correctness is not proven once by one test. It improves through repeated validation on representative workloads, edge cases, and stress patterns. A simulator used for architecture exploration should be checked repeatedly when new scheduling rules, memory behaviors, or control-flow decisions are introduced.

## Typical validation workflow

```mermaid
flowchart LR
    A[Define expected behavior] --> B[Run targeted tests]
    B --> C[Compare state and outputs]
    C --> D[Check ordering and timing]
    D --> E[Log mismatches and fix root cause]
    E --> B
```

A common workflow is:

- choose a representative workload or test case
- run it under the simulator
- compare outputs and internal states against a reference model or expected result
- inspect mismatches for semantic, ordering, or timing issues
- fix the root cause and re-run the regression suite

## Summary

Simulator correctness is established by verifying that the simulator’s functional behavior, state transitions, and timing semantics match the intended architecture at the chosen abstraction level. In practice, this means combining targeted tests, reference comparisons, and regression checks so that the model remains trustworthy as the design evolves.

# How to let software workloads run on a simulator?

To run a software workload in a simulator, the workload must be translated into the same conceptual flow that the real system would use: host-side submission, device-side command handling, execution scheduling, memory access, and result collection. The simulator does not usually run arbitrary software in a magical way; it runs the program semantics through modeled hardware state.

## Core idea

The software workload enters the simulator at a boundary where the host runtime or driver would normally submit work. From there, the simulator creates the modeled machine state needed for execution and advances the simulated system according to the architecture being studied.

This usually means:

- a workload or binary is loaded into the modeled memory image
- host-side commands or kernel launch requests are issued into the device model
- the device interface interprets those requests as register or command events
- the scheduler selects runnable work
- the execution engine processes instructions or kernels under the modeled resource rules
- memory and register state are updated as the work executes
- the final result is observed through outputs, logs, or memory state

## Typical execution path

```mermaid
flowchart LR
    A[Software Workload] --> B[Host Runtime / Driver]
    B --> C[Device Interface]
    C --> D[Command Queue / Register State]
    D --> E[Scheduler]
    E --> F[Execution Engine]
    F --> G[Memory and Register Updates]
    G --> H[Results / Trace / Metrics]
```

## What must be available

For a workload to run meaningfully on a simulator, the system must model the parts it depends on:

- executable or PTX-style instruction stream
- memory layout for input, output, and stack-like state
- command launch or queue semantics
- register-file and control-state behavior
- scheduling and resource constraints
- memory access and cache behavior when relevant

If any of these are missing, the simulator may execute “something,” but it will not faithfully represent the real software behavior.

## Practical workflow

In a GPU-oriented simulator, the usual workflow is:

- prepare the workload input and binary image
- map the program or kernel into the simulator’s memory model
- issue the launch or command request through the modeled host-device interface
- let the scheduler dispatch work to the execution model
- advance time or events according to the simulator’s abstraction level
- collect traces, state snapshots, or output buffers at the end

This is often how research kernels, compiler-generated code, and functional tests are run: not as raw host execution, but as architectural execution through the simulated device interface.

## Important distinction

A simulator does not simply “run software” in the same sense as native execution. It replays the workload through a modeled machine state machine. The simulator must therefore translate software behavior into device-visible events and state updates; otherwise it is only a partial or abstract stub.

## Summary

To let software run on a simulator, the workload must be injected at the same host/device boundary the real system uses, then advanced through the modeled command pipeline, scheduler, execution engine, and memory system. The key idea is not just running code, but faithfully representing the execution context and machine state that the software expects.

# How to do correlation between simulation and real silicon?

Simulation-to-silicon correlation is the process of checking whether a simulator’s predictions match the behavior observed on real hardware under the same or comparable workloads. It is essential because a simulator is only as useful as the degree to which its results reflect the real machine it is meant to model.

## Core idea

The goal is not to make the simulator identical to silicon in every detail, but to establish that the simulator captures the right trends, ordering, bottlenecks, and architectural effects for the questions being studied.

This usually means comparing several dimensions:

- functional output: the same program produces the same logical result
- performance trend: latency, throughput, and resource utilization move in the same direction
- state transitions: events occur in a realistic sequence
- bottleneck behavior: the same components appear to dominate behavior under pressure

## Practical workflow

A standard correlation flow is:

- choose representative workloads and a fixed input set
- run the same workload on real silicon and on the simulator
- collect comparable metrics such as execution time, memory behavior, occupancy, or throughput
- align the measured conditions and configuration settings
- compare the outputs and identify gaps in the model
- adjust the simulation fidelity or parameterization where the mismatch matters

```mermaid
flowchart LR
    A[Real Silicon] --> B[Collect Metrics]
    C[Simulator] --> D[Collect Metrics]
    B --> E[Compare Trends and States]
    D --> E
    E --> F[Adjust Model or Calibration]
    F --> C
```

## What to compare

The comparison should focus on metrics that are meaningful to the model:

- kernel execution time or elapsed time per workload
- memory latency and bandwidth behavior
- occupancy or utilization of execution resources
- branch behavior, queue occupancy, and scheduling patterns
- cache hit or miss behavior when relevant
- final output correctness of the workload

A simulator may be considered useful even when it does not perfectly match every low-level timing number, as long as its relative trends and architectural behavior are consistent with the real machine for the target design study.

## Important caveat

Correlation is usually easier when the simulator is validated against the right abstraction level. A functional simulator should be compared to functional behavior, while a cycle-approximate or detailed timing model should be compared to timing-relevant metrics. Comparing a low-detail model against extremely detailed silicon measurements can produce misleading mismatch even when the model is still valid for the intended purpose.

## Validation strategy

In practice, the best approach is layered validation:

- first verify functional equivalence on representative workloads
- then check timing trends and ordering under controlled benchmarks
- then compare the model against silicon for the specific metrics of interest
- finally keep regression checks in place so future changes are measured against the known correlation baseline

## Summary

Correlation between simulation and real silicon is a disciplined comparison process: run comparable workloads, measure comparable metrics, and check whether the simulator captures the same behavioral trends and bottlenecks. The goal is not perfect bit-for-bit reproduction of every hardware detail, but trustworthy agreement at the abstraction level needed for the architectural question being studied.