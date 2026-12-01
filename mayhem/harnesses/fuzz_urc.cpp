// Unsolicited result codes from the modem (module-cellular/at/src/Urc*.cpp): UrcFactory::Create
// picks the parser by URC head (+CLIP, +CMTI, +CPIN, +CREG, +CTZE, +CUSD, +QIND, +QIURC, +QSIMSTAT,
// RING, POWERED DOWN, ...), then the URC handlers read its fields — as ServiceCellular's
// CellularUrcHandler does after ATURCStream splits the modem stream into lines.
#include <UrcFactory.hpp>
#include <Urc.hpp>
#include <UrcClip.hpp>
#include <UrcCmti.hpp>
#include <UrcCpin.hpp>
#include <UrcCreg.hpp>
#include <UrcCtze.hpp>
#include <UrcCusd.hpp>
#include <UrcPoweredDown.hpp>
#include <UrcQind.hpp>
#include <UrcQiurc.hpp>
#include <UrcQSimstat.hpp>
#include <UrcRing.hpp>
#include <UrcResponse.hpp>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <string>

template <class T> static size_t opt(const T &o)
{
    return o.has_value() ? 1 : 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    const std::string msg(reinterpret_cast<const char *>(data), size);
    auto urc = at::urc::UrcFactory::Create(msg);
    if (!urc) {
        return 0;
    }
    volatile size_t sink = urc->isValid();
    sink += urc->getTokens().size() + urc->getUrcBody().size();
    using namespace at::urc;
    if (auto u = dynamic_cast<Clip *>(urc.get())) {
        if (u->isValid()) {
            sink += u->getNumber().size() + opt(u->getType()) + opt(u->getSubaddr()) + opt(u->getSatype()) +
                    opt(u->getAlpha()) + opt(u->getCLIValidity());
        }
    }
    else if (auto u = dynamic_cast<Cmti *>(urc.get())) {
        if (u->isValid())
            sink += u->getMemory().size() + u->getIndex().size();
    }
    else if (auto u = dynamic_cast<Cpin *>(urc.get())) {
        sink += opt(u->getMessage()) + opt(u->getState());
    }
    else if (auto u = dynamic_cast<Creg *>(urc.get())) {
        if (u->isValid()) {
            sink += u->isExtended() + u->isShort() + static_cast<size_t>(u->getStatus()) + opt(u->getLocation()) +
                    opt(u->getCellId()) + static_cast<size_t>(u->getAccessTechnology());
        }
    }
    else if (auto u = dynamic_cast<Ctze *>(urc.get())) {
        if (u->isValid()) {
            tm t = u->getTimeInfo();
            sink += t.tm_year + u->getTimeZoneOffset() + u->getTimeZoneString().size();
            const tm g = u->getGMTTime();
            sink += g.tm_hour;
        }
    }
    else if (auto u = dynamic_cast<Cusd *>(urc.get())) {
        if (u->isValid()) {
            sink += u->isActionNeeded() + opt(u->getMessage()) + static_cast<size_t>(u->getStatus());
        }
    }
    else if (auto u = dynamic_cast<Qind *>(urc.get())) {
        if (u->isValid()) {
            sink += u->isCsq() + opt(u->getRSSI()) + opt(u->getBER()) + u->isFota() + u->isFotaValid() +
                    opt(u->getFotaStage()) + u->getFotaParameter().size() + u->isSmsDone() + u->isAct();
            if (u->isAct())
                sink += u->getAct().size();
        }
    }
    else if (auto u = dynamic_cast<Qiurc *>(urc.get())) {
        if (u->isValid())
            sink += opt(u->getType()) + opt(u->getFirstParam());
    }
    else if (auto u = dynamic_cast<QSimstat *>(urc.get())) {
        if (u->isValid())
            sink += opt(u->getInsertedStatus()) + opt(u->getEnabled());
    }
    else if (auto u = dynamic_cast<Ring *>(urc.get())) {
        if (u->isValid())
            sink += opt(u->getType());
    }
    else if (auto u = dynamic_cast<PoweredDown *>(urc.get())) {
        sink += u->isNormalPowerDown() + u->isImmediatePowerDown();
    }
    else if (auto u = dynamic_cast<UrcResponse *>(urc.get())) {
        sink += static_cast<size_t>(u->getURCResponseType());
    }
    (void)sink;
    return 0;
}
