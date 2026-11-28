/**
 * Stateless commands example: Spark MAX motors driven with plain function calls, no motor objects or queue.
 * Serial commands (115200 baud): s0.25 duty cycle, p12.5 position, x stop.
 * Prefix with a motor ID (e.g. 1s0.5); omit it to affect all motors.
 * See README.md for wiring.
 */
#include "example_commands.h"

#include <SPI.h>
#include <commands.h>

using namespace CanControl;
namespace SparkCommands = CanControl::Commands::SparkMax;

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

static MCP2515 mcp(CS_PIN, 4000000UL); // 4 MHz SPI for an 8 MHz MCP2515 oscillator.
static bool    ready                      = false;
static bool    position_mode[MOTOR_COUNT] = {};
static float   setpoint[MOTOR_COUNT]      = {};

// One-shot mode does not retransmit, so retry each configuration frame a few times.
template <typename Send> static bool retry(Send send)
{
    for (uint8_t attempt = 0; attempt < 5; ++attempt)
    {
        const bool ok = send() == MCP2515::ERROR_OK;
        delay(10);
        if (ok)
            return true;
    }
    return false;
}

static bool configure_motor(uint8_t id)
{
    return retry([=] { return SparkCommands::reset_safe_parameters(mcp, id); }) &&
           retry([=] { return SparkCommands::set_pid_p(mcp, id, 0.1f); }) &&
           retry([=] { return SparkCommands::set_pid_i(mcp, id, 0.0f); }) &&
           retry([=] { return SparkCommands::set_pid_d(mcp, id, 0.0f); }) &&
           retry([=] { return SparkCommands::set_pid_f(mcp, id, 0.0f); });
}

void setup()
{
    Serial.begin(115200);
    if (mcp.reset() != MCP2515::ERROR_OK || mcp.setBitrate(CAN_1000KBPS, MCP_8MHZ) != MCP2515::ERROR_OK ||
        set_normal_one_shot_mode(mcp) != MCP2515::ERROR_OK)
    {
        Serial.println(F("MCP2515 setup failed: check wiring (try the spi_probe example)."));
        return;
    }
    for (uint8_t id = 1; id <= MOTOR_COUNT; ++id)
    {
        if (!configure_motor(id))
        {
            Serial.print(F("Failed to configure motor "));
            Serial.println(id);
            return;
        }
    }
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

    // Nothing is scheduled for you: send one frame every 5 ms, the heartbeat every 20 ms
    // (it enables the motors) and otherwise each motor's setpoint in turn.
    static unsigned long last_send      = 0;
    static unsigned long last_heartbeat = 0;
    static uint8_t       motor          = 0;
    const unsigned long  now            = millis();
    if (now - last_send < 5)
        return;
    last_send = now;

    if (now - last_heartbeat >= 20)
    {
        if (send_heartbeat(mcp, default_heartbeat()) == MCP2515::ERROR_OK)
            last_heartbeat = now;
        return;
    }

    const uint8_t id = motor + 1;
    if (position_mode[motor])
        SparkCommands::set_position(mcp, id, setpoint[motor]);
    else
        SparkCommands::set_duty_cycle(mcp, id, setpoint[motor]);
    motor = (motor + 1) % MOTOR_COUNT; // A lost setpoint is resent on the next round.
}
