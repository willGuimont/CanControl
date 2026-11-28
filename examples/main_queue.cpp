/**
 * Queued example: Spark MAX motors driven through the CanController, which schedules the heartbeat,
 * queued configuration frames and each motor's latest setpoint for you.
 * Serial commands (115200 baud): s0.25 duty cycle, p12.5 position, x stop.
 * Prefix with a motor ID (e.g. 1s0.5); omit it to affect all motors.
 * See README.md for wiring.
 */
#include "CanControl.h"
#include "example_commands.h"
#include "motors_queued/sparkmax_queued.h"

#include <SPI.h>

using namespace CanControl;

// Motors use CAN IDs 1..MOTOR_COUNT. Override with -DEXAMPLE_MOTOR_COUNT=N.
#ifndef EXAMPLE_MOTOR_COUNT
#define EXAMPLE_MOTOR_COUNT 4
#endif
static constexpr uint8_t MOTOR_COUNT = EXAMPLE_MOTOR_COUNT;
static_assert(MOTOR_COUNT >= 1 && MOTOR_COUNT <= 4, "EXAMPLE_MOTOR_COUNT must be between 1 and 4");

#ifdef CANCONTROL_MCP2515_CS_PIN
static constexpr uint8_t CS_PIN = CANCONTROL_MCP2515_CS_PIN;
#elif defined(ARDUINO_AVR_MEGA2560) || defined(__AVR_ATmega2560__)
static constexpr uint8_t CS_PIN = 53;
#else
static constexpr uint8_t CS_PIN = 10;
#endif

static MCP2515       mcp(CS_PIN, 4000000UL); // 4 MHz SPI for an 8 MHz MCP2515 oscillator.
static CanController can_controller(mcp);

static SparkMaxQueued motors[MOTOR_COUNT] = {
    {can_controller, 1},
#if EXAMPLE_MOTOR_COUNT >= 2
    {can_controller, 2},
#endif
#if EXAMPLE_MOTOR_COUNT >= 3
    {can_controller, 3},
#endif
#if EXAMPLE_MOTOR_COUNT >= 4
    {can_controller, 4},
#endif
};

static bool  ready                      = false;
static bool  position_mode[MOTOR_COUNT] = {};
static float setpoint[MOTOR_COUNT]      = {};

void setup()
{
    Serial.begin(115200);
    can_controller.set_heartbeat(false); // Keep motors disabled until they are configured.
    if (can_controller.setup(CAN_1000KBPS, MCP_8MHZ) != CanController::Error::Ok)
    {
        Serial.println(F("MCP2515 setup failed: check wiring (try the spi_probe example)."));
        return;
    }

    // Queue each motor's configuration, then flush it before the next motor so a small queue
    // (8 frames on the Uno) does not overflow. Failed frames are retried by the controller.
    for (uint8_t i = 0; i < MOTOR_COUNT; ++i)
    {
        motors[i].reset_safe_parameters();
        motors[i].set_pid_p(0.1f);
        motors[i].set_pid_i(0.0f);
        motors[i].set_pid_d(0.0f);
        motors[i].set_pid_f(0.0f);
        if (can_controller.flush() != CanController::Error::Ok)
        {
            Serial.print(F("Failed to configure motor "));
            Serial.println(i + 1);
            return;
        }
    }

    can_controller.set_heartbeat(true);
    ready = true;
    Serial.println(F("Ready: s0.25 = duty, p12.5 = position, x = stop, prefix an ID for one motor."));
}

static void apply_command(const Command& cmd)
{
    if (cmd.target_id > MOTOR_COUNT)
    {
        Serial.println(F("Invalid motor ID."));
        return;
    }
    if (cmd.type != Command::Type::Stop && cmd.type != Command::Type::DutyCycle && cmd.type != Command::Type::Position)
        return;

    for (uint8_t i = 0; i < MOTOR_COUNT; ++i)
    {
        if (cmd.target_id == 0 || cmd.target_id == i + 1)
        {
            position_mode[i] = cmd.type == Command::Type::Position;
            setpoint[i]      = cmd.type == Command::Type::Stop ? 0.0f : cmd.value;
        }
    }
}

static void read_commands()
{
    static char    line[24];
    static uint8_t length = 0;

    while (Serial.available())
    {
        const char c = Serial.read();
        if (c == '\n' || c == '\r')
        {
            line[length] = '\0';
            if (length != 0)
            {
                const Command cmd = parse_command(line);
                if (cmd.is_valid())
                    apply_command(cmd);
            }
            length = 0;
        }
        else if (length < sizeof(line) - 1)
        {
            line[length++] = c;
        }
    }
}

void loop()
{
    if (!ready)
        return;
    read_commands();

    // The controller sends at most one frame per call: heartbeat first, then queued frames,
    // then each motor's latest setpoint in turn.
    static unsigned long last_update = 0;
    const unsigned long  now         = millis();
    can_controller.update(now - last_update);
    last_update = now;

    // Refresh the setpoints; a motor stops if its setpoint is not refreshed for 100 ms.
    for (uint8_t i = 0; i < MOTOR_COUNT; ++i)
    {
        if (position_mode[i])
            motors[i].set_position(setpoint[i]);
        else
            motors[i].set_duty_cycle(setpoint[i]);
    }
}
