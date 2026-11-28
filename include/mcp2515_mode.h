#pragma once

#include <mcp2515.h>

namespace CanControl
{
    /**
     * @brief Puts the MCP2515 in normal one-shot mode (no automatic retransmission) and verifies it.
     *
     * Use this instead of MCP2515::setNormalOneShotMode(). In autowp-mcp2515 1.3.1 that function sets the
     * mode correctly but then compares the CANSTAT mode bits against the one-shot flag, which can never
     * match, so it always returns ERROR_FAIL.
     *
     * This switches to normal mode first, which the library verifies correctly (so a broken SPI link
     * still reports ERROR_FAIL), then sets the one-shot flag and ignores the bogus result.
     *
     * @return ERROR_OK on success, otherwise the error from entering normal mode.
     */
    inline MCP2515::ERROR set_normal_one_shot_mode(MCP2515& controller)
    {
        const MCP2515::ERROR error = controller.setNormalMode();
        if (error != MCP2515::ERROR_OK)
            return error;
        (void)controller.setNormalOneShotMode(); // Always ERROR_FAIL in autowp-mcp2515 1.3.1; see above.
        return MCP2515::ERROR_OK;
    }
} // namespace CanControl
