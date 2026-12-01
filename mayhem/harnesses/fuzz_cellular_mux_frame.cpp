// CMUX (TS 07.10) frame reassembly + parsing of modem UART bytes, as done by
// CellularMux::parseCellularResultCMUX / sendFrameToChannel (module-cellular/modem/mux).
#include <CellularMuxFrame.h>
#include <cstddef>
#include <cstdint>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    // Same byte loop as CellularMux::parseCellularResultCMUX, with per-input state.
    std::vector<uint8_t> currentFrame;
    bool frameStartDetected = false;
    volatile size_t sink    = 0;
    for (size_t i = 0; i < size; ++i) {
        uint8_t character = data[i];
        if (frameStartDetected || character == TS0710_FLAG) {
            currentFrame.push_back(character);
            if (frameStartDetected && character == TS0710_FLAG) {
                if (currentFrame.size() == 2) {
                    currentFrame.erase(currentFrame.begin());
                }
                if (CellularMuxFrame::isComplete(currentFrame)) {
                    frameStartDetected = false;
                    // sendFrameToChannel
                    CellularMuxFrame frame(currentFrame);
                    sink += CellularMuxFrame::getFrameDLCI(currentFrame);
                    sink += frame.getFrameDLCI();
                    sink += frame.getData().size();
                    sink += frame.getFrameStatus();
                    sink += frame.getFrame().Control;
                    // re-serialize the parsed frame (DLCChannel replies use this path)
                    sink += frame.getFrame().serialize().size();
                    currentFrame.clear();
                    continue;
                }
            }
            frameStartDetected = true;
        }
    }
    (void)sink;
    return 0;
}
