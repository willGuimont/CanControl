#include "motors_queued/sparkmax_queued.h"

#include "commands.h"

namespace CanControl
{
    SparkMaxQueued::SparkMaxQueued(CanController& controller, uint8_t device_id)
        : SparkMax(device_id), can_controller_(&controller)
    {
        registered_ = can_controller_->add_periodic_sender(this) == CanController::Error::Ok;
    }

    SparkMaxQueued::~SparkMaxQueued()
    {
        if (registered_)
            can_controller_->remove_periodic_sender(this);
    }

    MCP2515::ERROR SparkMaxQueued::dispatch_frame(const LowLevel::SparkMax::spark_can_frame& frame, bool periodic)
    {
        struct can_frame out{};
        LowLevel::basic_to_can_frame(frame, &out);

        if (periodic)
        {
            if (!registered_)
                return MCP2515::ERROR_FAILINIT;
            periodic_frame_     = out;
            has_periodic_frame_ = true;
            last_update_ms_     = can_controller_->now_ms();
            return MCP2515::ERROR_OK;
        }

        if (can_controller_->queue_frame(out) == CanController::Error::Ok)
        {
            return MCP2515::ERROR_OK;
        }
        else
        {
            return MCP2515::ERROR_FAILTX;
        }
    }

    bool SparkMaxQueued::get_periodic_frame(can_frame& frame, unsigned long now_ms)
    {
        // Status frames are lost if the SPARK resets, so re-enable them periodically.
        // Not retried on a failed send; the next attempt happens one period later.
        if (!status_enable_sent_ || now_ms - last_status_enable_ms_ >= STATUS_ENABLE_PERIOD_MS)
        {
            frame               = Commands::to_can_frame(Commands::SparkMax::build_status_frames_enabled(device_id_));
            status_enable_sent_ = true;
            last_status_enable_ms_ = now_ms;
            return true;
        }

        if (!has_periodic_frame_)
            return false;

        // Check timeout
        if (now_ms - last_update_ms_ > SAFETY_TIMEOUT_MS)
        {
            // Timeout: Stop sending
            return false;
        }

        frame = periodic_frame_;
        return true;
    }

} // namespace CanControl
