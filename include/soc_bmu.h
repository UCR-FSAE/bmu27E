#pragma once

#include "soc_estimator.h"

// Call once per fresh filter output, even on a fault.
template <typename Reading>
inline SocEstimator::Status updateSoc(SocEstimator& soc, uint32_t nowMs,
                                      const Reading& reading) {
    return soc.update(nowMs, reading.averageA, reading.disconnectFault);
}
