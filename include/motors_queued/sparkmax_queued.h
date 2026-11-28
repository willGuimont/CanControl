#pragma once

#include "can_controller.h"
#include "motors/sparkmax.h"

namespace CanControl
{
    /**
     * @brief Queue-based wrapper for Spark Max motors.
     * Inherits from SparkMax logic but sends frames via the CanController queue
     * or stored periodic senders rather than immediate transmission.
     *
     * As a periodic sender it also re-enables the default status frames every second, since a
     * SPARK forgets that setting when it resets.
     */
    class SparkMaxQueued : public SparkMax, public CanController::PeriodicSender
    {
      public:
        SparkMaxQueued(CanController& controller, uint8_t device_id);
        ~SparkMaxQueued() override;

        SparkMaxQueued(const SparkMaxQueued&)            = delete;
        SparkMaxQueued& operator=(const SparkMaxQueued&) = delete;

        /**
         * @brief Implementation of PeriodicSender interface.
         * Sends the status-frame enable once per STATUS_ENABLE_PERIOD_MS, otherwise the most recent
         * control frame if available.
         *
         * @param frame Destination for the current control frame.
         * @param now_ms Current monotonic time.
         * @return true If a non-expired control frame is available.
         */
        bool get_periodic_frame(can_frame& frame, unsigned long now_ms) override;

      protected:
        MCP2515::ERROR dispatch_frame(const LowLevel::SparkMax::spark_can_frame& frame, bool periodic = false) override;

      private:
        CanController*             can_controller_;
        can_frame                  periodic_frame_;
        bool                       has_periodic_frame_ = false;
        bool                       registered_         = false;
        unsigned long              last_update_ms_     = 0;
        static const unsigned long SAFETY_TIMEOUT_MS   = 100;

        bool                       status_enable_sent_     = false;
        unsigned long              last_status_enable_ms_  = 0;
        static const unsigned long STATUS_ENABLE_PERIOD_MS = 1000;
    };

} // namespace CanControl
