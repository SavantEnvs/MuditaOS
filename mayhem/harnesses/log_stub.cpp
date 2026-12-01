// Logging sink for the fuzz harnesses: the firmware's logger writes to the RTT/UART device;
// here every log call is a no-op (same as upstream's test/mock-logs.cpp).
#include <log/log.hpp>
#include <cstdarg>
extern "C" {
int log_Log(LoggerLevel, const char *, int, const char *, const char *, ...) { return 0; }
int log_Printf(const char *, ...) { return 0; }
void log_WriteToDevice(const uint8_t *, unsigned) {}
size_t log_getMaxLineLength() { return 4096; }
}
