#pragma once
/* Private tmpfs bridge limits, shared by the C backend and Qt reader. */
enum {
    TS_CALL_FRAME_MAGIC = 0x31565354,
    TS_CALL_FRAME_MAX_WIDTH = 1280,
    TS_CALL_FRAME_MAX_HEIGHT = 960
};
