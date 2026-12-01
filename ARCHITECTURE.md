# Software Architecture — Milestone M0

## Purpose and status

This document records the finalized Milestone M0 software architecture for the Automotive Side Mirror Control university project described in REQUIREMENTS.md. The architecture decisions below are the baseline for later detailed design and implementation. Unresolved functional and hardware decisions remain explicitly open; no pin mapping, electrical limits or peripheral instances are assigned here. Finalizing this document does not authorize source generation, peripheral configuration, Git commits or pushes.

### Stage I and Student 2 scope

This architecture covers only Stage I, Semester VII – Electrical Machines and Drives (EMZ). The team has two students: Student 1 owns the electrical schematic and hardware design; Student 2 owns software architecture, embedded software implementation and software documentation. Work in this repository is limited to Student 2 responsibilities, including functional software testing, software integration on confirmed hardware and demonstration support.

Student 1 supplies confirmed circuit information, pin mapping and hardware constraints. Student 2 documents the software interfaces and unresolved hardware dependencies, then implements software against that confirmed information. Hardware-dependent software remains part of Student 2's work; electrical schematic and hardware design do not.

Stage II (automotive standards for design and manufacturing), automotive-standard compliance testing, automotive-standard compliance documentation and certification activities are excluded. All Stage I functionality remains: manual and automatic positioning, PWM, synchronized ADC feedback, motor current monitoring, three-position memory with ±10 ADC-unit restore accuracy, supported electrical/logical diagnostics, PC communication and the selected accessory functionality. Functional software testing, technical documentation and demonstration remain required.

The software uses C and STM32 HAL libraries, a cooperative main loop and small state machines. No RTOS or dynamic memory allocation is used. Module state and buffers have fixed, bounded storage. Application logic depends on project-owned hardware interfaces, keeping it testable without an STM32 board.

Use simple modules, explicit interfaces and small state machines. Add complexity only when needed to satisfy or demonstrate Stage I behavior; no industrial compliance framework or certification process is part of this design.

### Confirmed M0 decisions

- Retain the Application, Hardware Abstraction and STM32 Platform layers.
- Execute bounded, non-blocking work in a cooperative main loop without an RTOS or dynamic memory allocation.
- Drive only one motor axis at a time.
- Give X priority when valid manual requests for different axes occur simultaneously.
- Perform automatic positioning in X-then-Y order; manual movement cancels automatic movement.
- Require both axes to reach their targets within ±10 ADC units and support three stored X/Y positions.
- Transmit telemetry every 1000 ms.
- Defer CRC, alive counter and cybersecurity bonus features until mandatory functionality is complete.
- Keep accurate positioning at startup in scope; its target and activation behavior are unresolved functional requirements.

## Three-layer organization

Dependencies flow from Application Layer to Hardware Abstraction Layer to STM32 Platform Layer. The project-owned Hardware Abstraction Layer is distinct from the vendor STM32 HAL in the platform layer. Application modules must not include STM32 HAL headers, access registers or reference peripheral handles.

### Application Layer

| Module | Responsibility | Dependencies |
| --- | --- | --- |
| Application coordinator | Initialize modules, schedule periodic work and pass events and snapshots between modules. | Application modules and hardware interface lifecycle functions. |
| Mirror control | Own IDLE, MANUAL, AUTOMATIC and FAULT modes; arbitrate buttons, remote requests and memory recall; coordinate the two axes and cancellation. | Position control, diagnostics, button input and motor driver interfaces. |
| Position control | Compare targets with valid position feedback, request direction and duty, detect completion and report lack of progress or timeout. It does not write motor outputs. | Feedback snapshots and elapsed time supplied by the coordinator; configurable movement policy. |
| Memory management | Support three X/Y position slots, validate stored records and coordinate save/load operations. | Non-volatile storage interface and valid position snapshots. Recall passes a target to mirror control. |
| Diagnostics | Evaluate feedback freshness, plausibility, motion progress, current and available driver diagnostic signals; maintain fault records and motion permission. | Acquisition and driver status snapshots; logical fault reports from other modules. |
| Communication protocol | Assemble bounded lines, parse and validate requests, produce command events and format periodic telemetry. | Communication transport; position and diagnostic snapshots supplied by the coordinator. |
| Heater control | If included in final scope, manage requested heater state and available electrical diagnostics. | Heater output interface and diagnostics. |
| Turn indicator control | If included, manage brightness and timed ON/OFF phases without delays. | PWM output interface and elapsed time. |

Mirror control is the only application module authorized to request motor movement. Diagnostics can revoke permission and request shutdown; neither protocol parsing nor memory recall bypasses mirror control. The coordinator passes data explicitly rather than allowing unrestricted access to module internals.

Heater and turn indicator modules remain conditional until the accessory choice within Stage I is confirmed. Their faults are recorded separately; whether a particular accessory fault must also inhibit mirror motion depends on confirmed shared power and protection circuitry.

### Hardware Abstraction Layer

| Interface/module | Responsibility |
| --- | --- |
| Button inputs | Read logical button states and debounce them using elapsed time; expose stable states and press/release events for all eight named buttons. |
| Motor driver control | Own the complete output combination for both motors, enforce shared-terminal restrictions and direction transitions, expose driver status and provide an idempotent stop-all operation. |
| ADC acquisition | Publish coherent X/Y feedback and available current measurements with timestamps, sequence identifiers and validity status. Hide the acquisition mechanism. |
| PWM outputs | Apply bounded duty requests to confirmed outputs. Motor PWM is owned through the motor driver module; the application must not change motor PWM directly. |
| Non-volatile storage | Read and write bounded records, report busy/completed/error status and hide the selected memory technology. |
| Communication transport | Receive and transmit bounded byte buffers asynchronously; expose overflow, busy and transport errors without parsing commands. |
| Heater output | If required, expose heater enable/disable and supported diagnostic status through the confirmed switching hardware. |
| Time service | Provide a monotonic time value for scheduling and elapsed-time comparisons. |

The motor driver module may use PWM outputs internally. Other modules must not write those channels or shared motor outputs. Hardware interfaces translate logical requests into platform operations without exposing STM32 types upward.

### STM32 Platform Layer

This layer contains STM32 HAL, CubeMX-generated startup and initialization, peripheral configuration, interrupt handlers and small integration hooks. Peripheral instances and settings are selected only after hardware confirmation.

Interrupts and HAL callbacks record events or transfer completed data to hardware-interface buffers. They do not parse commands, write NVM or run positioning algorithms. Data shared with the main loop must be transferred as coherent snapshots using a suitable short critical section or buffer handoff.

CubeMX-generated files are edited only inside USER CODE sections unless explicitly requested. Application and project hardware-interface implementations remain in separate files.

## Proposed file structure

The following paths are proposals, not files to generate at this stage. Existing CubeIDE project conventions should be retained when the project is configured.

```text
AGENTS.md
REQUIREMENTS.md
ARCHITECTURE.md
App/
  Inc/
    app.h
    mirror_control.h
    position_control.h
    memory_manager.h
    diagnostics.h
    protocol.h
    heater_control.h          (if selected)
    turn_indicator.h          (if selected)
    app_types.h
  Src/
    corresponding application .c files
Hardware/
  Inc/
    buttons.h
    motor_driver.h
    acquisition.h
    pwm_output.h
    nvm_storage.h
    comm_transport.h
    heater_output.h           (if selected)
    time_service.h
  Src/
    corresponding STM32-backed interface .c files
Core/                        (CubeMX-generated project code and integration hooks)
Drivers/                     (STM32 HAL and device support)
Tests/
  fakes/                     (host implementations of hardware interfaces)
  application/               (hardware-independent behavior tests)
```

Header files expose only the operations and data needed by clients. Module state remains private. Shared application types describe axes, X/Y positions, movement requests, status and fault identifiers; they contain no peripheral definitions. Avoid a generic framework or dynamic allocation for this small project.

## Interfaces and data flow

Interfaces should use explicit units and bounded buffers. Operations return success, busy, invalid request or error as applicable. Exact C declarations belong in the later detailed module design.

| Boundary | Proposed contract |
| --- | --- |
| Buttons to mirror control | Stable logical states and edge events; contradictory directions produce no movement on that axis. |
| Acquisition to application | A complete sample containing X and Y in ADC units, available current readings, capture time, sequence number and validity per measurement. Unsupported measurements are explicitly unavailable. |
| Protocol/memory to mirror control | A validated X/Y target request in ADC units with its origin; mirror control accepts, rejects or cancels according to current mode and fault state. |
| Position control to mirror control | Requested axis/direction/duty, target reached, or a motion fault. This describes intent without selecting electrical output states. |
| Mirror control to motor driver | Request one axis, direction and PWM duty, or stop all. The driver validates every request against the supported topology and shutdown state. |
| Diagnostics to mirror control | Current motion permission, active fault snapshot and shutdown request. A stop request takes priority over movement. |
| Memory management to storage | Start record read/write and poll completion; records include slot validity, format version and an integrity check. |
| Protocol to transport | Queue a bounded transmit buffer or consume received bytes; transport retains/copies buffers according to a documented ownership contract until completion. |

PWM requests use a documented logical duty scale, converted below the application boundary. ADC values remain ADC units; conversion to angles is outside the current requirements. Valid target ranges, current scaling and fault thresholds require confirmed hardware and calibration.

### Communication behavior

The protocol module emits `YYYY,XXXX,ERROR_CNT,ERR_0,...,ERR_N\r\n` every 1000 ms, using one coherent position/fault snapshot. Parsing accepts mirror commands in the specified order `MIR,YYYY,XXXX,CRC\r\n`; internal structures use named X and Y fields to prevent order mistakes.

If selected, `TURNINDC,PWM,T_ON,T_OFF,CRC,ACNT\r\n` controls brightness from 0 to 100% and ON/OFF durations from 0 to 1000 ms. Parsing checks field counts, numeric syntax, overflow, ranges and bounded line length before producing events. Invalid commands do not change outputs. Partial lines are buffered within a fixed limit; oversized input is discarded through the next line terminator so parsing can recover.

CRC, the turn indicator alive counter and cybersecurity bonus features are deferred until all mandatory functionality is complete. They do not add modules or implementation work to the mandatory baseline. Preserve the documented command formats; define how CRC and ACNT fields are handled while their validation is disabled before implementing the baseline parser. Any later bonus algorithms and acceptance rules require separate detailed design. Basic bounds, syntax and range checks remain mandatory parser behavior.

Error identifiers, ERROR_CNT meaning, the no-error representation, acknowledgments and invalid-feedback telemetry are pending protocol clarification. Telemetry scheduling must not block motor supervision when transport is busy; buffering and overload behavior must be bounded and documented.

## Non-blocking execution model

Each main-loop iteration performs bounded work:

1. Consume completed acquisition and driver status updates, then evaluate urgent faults.
2. Update debounced buttons and parse a bounded amount of received data.
3. Process requests, cancellation and mode changes.
4. Advance position control and apply a permitted motor request, or stop all.
5. Advance selected accessory state machines and storage operations.
6. Queue telemetry when its 1000 ms interval expires and service transport completion.

Periodic work uses elapsed-time checks against a monotonic clock, including counter wraparound. No application module uses blocking delays, waits for a button release or spins until a motor reaches its target. Acquisition, control and diagnostic periods must be chosen from hardware timing and measured main-loop execution time; no arbitrary rates are fixed here.

Interrupt handlers remain short. Where supported and appropriate, ADC and transport backends use interrupt-driven or DMA transfers. Selecting either mechanism is deferred to peripheral design. A feedback snapshot is published only after the configured acquisition group completes, avoiding mixed X/Y samples. Synchronized acquisition requires a confirmed common trigger and a documented bound on inter-channel skew; sequential ADC channels must not be described as simultaneous measurements.

NVM operations need particular care: an asynchronous interface alone does not prevent internal flash programming from stalling the CPU. Select a backend with acceptable timing, or perform saves only with motion stopped and verify that the stall is compatible with diagnostics and communication requirements. Long writes and busy storage must never delay a required motor stop.

## Initialization sequence

1. Establish electrically safe outputs as early as the confirmed hardware permits. Reset-state safety must also be provided by the circuit; software cannot guarantee output levels before it runs.
2. Initialize STM32 HAL, clocks and confirmed peripherals through CubeMX-generated initialization.
3. Initialize hardware interfaces with motor and heater outputs disabled and the indicator inactive.
4. Initialize application state, diagnostics and the communication parser; no movement request is active.
5. Read and validate saved position records. Missing or corrupt records leave their slots unavailable and do not initiate movement.
6. Start acquisition and transport, then wait through normal loop processing for valid feedback and initial diagnostic status.
7. Permit movement only when readiness checks pass. Initialization failure leaves motion inhibited and exposes diagnostics when communication is available.

Accurate positioning at startup is required by the assignment. The startup target (including its source) and the activation behavior are unresolved functional requirements; neither automatic recall of a saved slot nor exclusion of startup movement is assumed. Confirm these rules before implementing startup positioning. Once confirmed, startup positioning uses the same guarded X-then-Y automatic control path, ±10 ADC-unit accuracy and manual cancellation behavior, and may begin only after readiness checks pass. Define behavior for a missing or invalid startup target as part of that clarification.

## Manual and automatic positioning

### Shared motor terminal

The preliminary schematic describes two motors with a shared terminal. Treat them as one coordinated actuator assembly, not two independent H-bridges. All common-terminal and motor output changes belong to the motor driver module, which must implement a verified topology-specific output table.

The M0 scheduling decision moves only one axis at a time, for both manual and automatic operation. This simplifies arbitration and avoids assuming simultaneous drive is supported. It does not establish electrical safety by itself: the confirmed circuit must show how the inactive motor is prevented from moving, how the shared node behaves and which stop and reversal states are valid. Motion must remain disabled until these states are verified.

Direction reversal or changing the active axis passes through a verified stop state. Any required transition interval is implemented as a timed driver state, without blocking the application. Brake/coast behavior, output disable sequencing and transition timing remain hardware decisions. Simultaneous motor-axis movement is excluded from the M0 architecture.

### Manual movement

Directional buttons request movement while held. Release stops the active movement. Opposite buttons for the same axis cancel that axis request. X receives priority when both axes have valid manual requests; Y can run when no valid X request remains. Switching axes passes through the verified stop state.

A valid manual movement request cancels automatic movement. Fault inhibition overrides every request. Manual motion still observes feedback validity, configured travel limits, current monitoring and motion timeout/progress supervision; holding a button must not bypass protection.

### Automatic movement and memory recall

A valid remote target or saved position starts the same automatic state machine. Automatic sequencing is X followed by Y, skipping an axis already within tolerance. Startup positioning will use this path once its unresolved target and activation rules are confirmed. For each axis, compare target and measured position, select direction and request bounded PWM duty. Stop that axis when its absolute error is at most 10 ADC units. A simple initial control policy is fixed bounded duty with tolerance-based stopping; duty, sampling rate and any need for reduced duty near the target must be validated on the actual mechanism.

After both axes stop, check a fresh coherent feedback pair and report completion only when both axes are within ±10 ADC units. Mechanical coupling, overshoot or settling may require bounded correction attempts; timeout and progress limits prevent endless retries. The required accuracy must be demonstrated by tests, not assumed from the stopping rule.

A new valid remote target replaces the current automatic target through a stop and re-evaluation transition. Invalid targets are rejected without changing motion. A save request captures a coherent valid X/Y pair while stopped, then stores it in the selected slot. Button gestures for selecting, saving and recalling three slots using MEM_SAVE and MEM_SET remain to be defined; no gesture mapping is assumed.

## Fault handling and safe motor shutdown

Diagnostics distinguishes electrical faults supported by hardware from logical faults detected by software. Proposed logical checks include stale/invalid position feedback, implausible readings, target range violations, motion without expected progress and movement timeout. Electrical checks use confirmed driver diagnostic outputs and current-sense circuitry; position ADC readings alone cannot establish short-to-ground, short-to-battery or open-circuit diagnoses.

Diagnostic capabilities and valid detection conditions must be documented for each confirmed driver/circuit. Unsupported electrical diagnoses must be identified as unavailable. Thresholds, debounce/filter intervals, maximum drive duration and travel boundaries require hardware data and testing; none are invented here.

For a motion-inhibiting fault:

1. Revoke motion permission and request stop-all for both motors, including the shared-terminal output state.
2. Cancel active automatic movement and enter FAULT mode. The driver rejects further drive requests while inhibited.
3. Record the fault and expose it in telemetry. Retain any fault history separately from current active status if required by the final error-count definition.
4. Resume only after the underlying condition clears, valid feedback returns and an explicitly defined reset/rearm policy permits it. Do not automatically resume a previously interrupted target.

Stop-all must be safe to repeat and valid from every driver state, including initialization and reversal. The electrical meaning of safe stop must be established from the final circuit; neither braking nor coasting is assumed. The actual short-circuit protection path and shutdown latency must be verified against driver and circuit requirements. A cooperative software loop must not be treated as a substitute for any required hardware protection. An interrupt may trigger an immediate confirmed disable operation when supported, with fault processing deferred to the main loop.

Transport failures or malformed commands are recorded/handled without bypassing movement checks. Whether loss of PC communication should cancel an accepted autonomous move is an unresolved behavior requirement. Storage errors leave the affected slot unavailable; updates must not silently corrupt other valid slots.

## Hardware-independent testing strategy

Build application modules on a host compiler against fake hardware interfaces and a controllable monotonic clock. Tests feed button events, complete feedback snapshots, driver faults, storage completions and byte streams, then inspect state transitions, motor requests and transmitted messages. No real delays or STM32 headers are needed.

Cover the following behaviors:

- Manual start/release, contradictory buttons, two-axis arbitration and manual cancellation of automatic motion.
- X/Y command ordering, malformed/oversized/partial input, numeric bounds, and telemetry cadence and exact terminators under transport backpressure.
- Automatic movement in both directions, axes already within tolerance, final two-axis verification, overshoot, stale feedback, stalled motion and bounded failure recovery.
- Shared-terminal scheduling: never request two active axes; reversal and axis changes pass through stop; faults stop both motors from every state.
- Three-slot save/recall, uninitialized/corrupt records, busy/error storage, interrupted-write recovery and preservation of unaffected slots.
- Every motion-inhibiting fault, rearm rules and prevention of accidental restart.
- Time counter wraparound and variable loop timing; accessory timing boundaries including zero durations once their semantics are defined.
- Startup target selection, activation and invalid-target behavior once clarified, including readiness gating, X-then-Y movement, manual cancellation and ±10 ADC-unit accuracy.

Host tests verify decisions and interface contracts. Student 2's board integration tests use output truth tables and circuit constraints confirmed by Student 1. Verify software output sequencing, inactive-motor behavior, reset behavior, acquisition synchronization/skew, current measurement calibration, PWM operation, actual shutdown latency, NVM timing and power-loss behavior, virtual COM communication and ±10 ADC-unit restore accuracy on the confirmed hardware. Hardware design verification remains Student 1's responsibility. Record functional test specifications and results as Stage I software deliverables; these tests do not constitute automotive-standard compliance testing or certification.

## Technical documentation and demonstration

Student 2 provides the software architecture, detailed module design, algorithms and interface specifications, source code, functional test specifications/results, user manual, compiled HEX file and GitHub version tag/Wiki documentation. Keep documentation focused on how to build, operate, test and explain the Stage I software. Repository publication actions follow the milestone approval rule in AGENTS.md.

Prepare a Stage I functional demonstration on the confirmed hardware showing manual movement, automatic X/Y positioning, PWM control, ADC feedback, three-slot save/recall with ±10 ADC-unit accuracy, supported diagnostics and motor shutdown, PC commands and 1000 ms telemetry, and the selected accessory. Use simulated fault inputs in host tests where board fault injection is not supported or suitable, and clearly distinguish simulated results from board measurements. Demonstration preparation is Student 2 software work coordinated with Student 1 for hardware availability and constraints.

Include accurate startup positioning in the demonstration after its target and activation behavior are clarified. Record those rules and their functional test results in the technical documentation.

No automotive-standard compliance documentation, compliance test campaign or certification activity is a deliverable.

## Decisions requiring confirmation

The confirmed M0 decisions above are settled. The following functional and hardware details remain unresolved and must not be invented:

- Startup positioning target and target source, activation behavior, and handling of a missing or invalid startup target. Accurate startup positioning itself remains mandatory.
- Exact STM32 device, board, supply and final pin mapping.
- Final motor driver parts and wiring, shared-terminal topology, legal output combinations, inactive-motor behavior, stop mode and reversal timing.
- PWM channels, frequency, polarity, duty limits and control timing.
- Position sensor wiring, ADC resolution/reference, valid ranges, calibration, acquisition trigger and acceptable X/Y sample skew.
- Current-sense circuitry, per-motor measurement availability, scaling, diagnostic signals and fault thresholds/detection conditions.
- Hardware protection and reset behavior, fault response deadlines, shutdown mechanism and rearm policy.
- Communication physical interface and virtual COM implementation; packet field details, fault encoding, handling of deferred CRC/ACNT fields and communication-loss behavior. Bonus CRC, alive-counter and cybersecurity design remains deferred until mandatory functionality is complete.
- NVM technology, record layout, integrity and interrupted-write strategy, endurance and programming-time constraints.
- Memory-slot button gestures, motion duty policy, progress/timeout limits and settling/correction policy.
- Heater versus turn indicator scope, their output/diagnostic circuits, zero-duration indicator behavior and any shared-power fault effects.

Resolve hardware decisions with Student 1 and discuss software decisions before implementing the affected modules or configuring peripherals. These open decisions concern Stage I implementation, not expansion into Stage II. Git commits and pushes occur only at approved project milestones with explicit approval for the respective action, as required by AGENTS.md.
