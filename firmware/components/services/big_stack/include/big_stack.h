#ifndef BIG_STACK_H_
#define BIG_STACK_H_

#include <functional>

// Image decoding (stb_image's PNG/zlib, TJpgDec) keeps several KB of tables on the stack: more
// than the 8 KB UI tasks have. Run on one of those, it overflowed into nearby memory and hung
// the board in an interrupt-watchdog boot loop (#203). Run() hands `work` to one worker with a
// 24 KB stack (in PSRAM) and waits for it to finish. Called from the worker itself, it just
// runs `work`. `work` must not touch flash (NVS, OTA): a flash operation from a PSRAM stack
// asserts. SD card reads and writes are fine.
namespace big_stack {

void Run(const std::function<void()>& work);

}  // namespace big_stack

#endif  // BIG_STACK_H_
