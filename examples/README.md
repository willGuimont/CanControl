# Examples

See the [hardware setup](../README.md#hardware-and-wiring) before uploading.
Run these commands from the repository root after [cloning](../CONTRIBUTING.md).

## Choose an example

| Example | Source | Uno environment | Mega environment |
| :--- | :--- | :--- | :--- |
| One Spark MAX, position control, homing, and telemetry | [main.cpp](main.cpp) | `uno` | `mega` |
| Spark MAX motors with automatic scheduling (Uno: 4, Mega: 1) | [main_queue.cpp](main_queue.cpp) | `uno_queue` | `mega_queue` |
| Spark MAX motors with manual scheduling (Uno: 4, Mega: 1) | [main_commands.cpp](main_commands.cpp) | `uno_commands` | `mega_commands` |

For example, upload the queued sketch to a Mega and open its serial monitor:

```bash
pio run -e mega_queue -t upload
pio device monitor -b 115200
```

Replace `mega_queue` with another environment from the table as needed.
The examples default to CS pin 10 on Uno and 53 on Mega. To override it, append
`-DCANCONTROL_MCP2515_CS_PIN=<pin>` to the environment's existing `build_flags`.
Match the oscillator setting in the sketch to your MCP2515 module.

## Scheduling and CTRE motors

Direct and stateless APIs attempt each transmission once and return
`MCP2515::ERROR`; the caller handles errors, retries, and timing. Send heartbeats
about every 20 ms and space motor commands (the examples use about 5 ms).
For multiple motors, use round-robin updates to avoid exhausting transmit buffers.

The queued API handles scheduling and retries when you call
`can_controller.update(dt_ms)` regularly from `loop()`, passing elapsed milliseconds.
It does not run in a background thread. Avoid blocking the loop.

For Talon SRX or Victor SPX, send CTRE global enable about every 20 ms:

- Direct: `CanControl::TalonSrx::send_global_enable(mcp2515, true)`.
- Stateless: `CanControl::Commands::send_ctre_global_enable(mcp2515, true)`.
- Queued: call `can_controller.set_ctre_global_enable(true)` during setup;
  use `<motors_queued/talonsrx_queued.h>` or `<motors_queued/victorspx_queued.h>`.

## Serial commands

Send commands at **115200 baud**, ending each line with a newline.
Omit the ID (or use 0) to target all/default motors. The basic sketch accepts its
configured motor ID; the queued and stateless sketches accept IDs 1 to `EXAMPLE_MOTOR_COUNT`
(4 on Uno, 1 on Mega).
Unsupported IDs are rejected without changing motor commands.

| Command | Syntax | Example | Description |
| :--- | :--- | :--- | :--- |
| **Speed / Duty Cycle** | `[<id>]s<float>` | `s0.25` or `1s0.5` | Set duty cycle / speed [-1.0, 1.0] |
| **Position** | `[<id>]p<float>` | `p12.5` or `2p-5.0` | Set position setpoint |
| **Stop** | `[<id>]x` | `x` or `1x` | Stop motor(s) |
| **Help** | `h` | `h` | Print available commands (main.cpp) |
| **Homing Start** | `z` | `z` | Start homing (main.cpp) |
| **Homing Cancel** | `c` | `c` | Cancel homing and stop (main.cpp) |

## Memory use

The table shows static SRAM and flash usage from the compiled examples,
with percentages of each PlatformIO target's available capacity.

| Example | Board | Motors | PlatformIO environment | SRAM used / available | Flash used / available |
| :--- | :--- | ---: | :--- | ---: | ---: |
| Basic OOP | Uno | 1 | `uno` | 981 / 2,048 B (47.9%) | 13,326 / 32,256 B (41.3%) |
| Queued OOP | Uno | 4 | `uno_queue` | 758 / 2,048 B (37.0%) | 11,776 / 32,256 B (36.5%) |
| Stateless commands | Uno | 4 | `uno_commands` | 280 / 2,048 B (13.7%) | 7,782 / 32,256 B (24.1%) |
| Basic OOP | Mega 2560 | 1 | `mega` | 981 / 8,192 B (12.0%) | 14,036 / 253,952 B (5.5%) |
| Queued OOP | Mega 2560 | 1 | `mega_queue` | 1,470 / 8,192 B (17.9%) | 12,124 / 253,952 B (4.8%) |
| Stateless commands | Mega 2560 | 1 | `mega_commands` | 265 / 8,192 B (3.2%) | 8,442 / 253,952 B (3.3%) |

- **Basic OOP** ([`examples/main.cpp`](main.cpp)): one Spark MAX, serial
  commands, position control, and homing with received telemetry.
- **Queued OOP** ([`examples/main_queue.cpp`](main_queue.cpp)): one to four
  Spark MAX motors (CAN IDs 1..N, set with `-DEXAMPLE_MOTOR_COUNT=N`, default 4), per-motor
  commands, and automatic scheduling. The Uno build drives four motors with an eight-frame queue
  (`-DCANCONTROL_QUEUE_SIZE=8`); the Mega build drives one motor with the default 64-frame queue.
- **Stateless commands** ([`examples/main_commands.cpp`](main_commands.cpp)):
  one to four Spark MAX motors (`-DEXAMPLE_MOTOR_COUNT=N`, default 4; the Mega build uses 1) with
  per-motor setpoints, manual round-robin scheduling, and a fixed serial input buffer. Configuration
  frames are retried a few times since one-shot mode does not retransmit. No motor objects or queue.

These examples have different features, so their totals illustrate practical
memory use rather than comparing identical workloads. The standalone CAN sniffer
is not included because it has no configured PlatformIO build environment.

