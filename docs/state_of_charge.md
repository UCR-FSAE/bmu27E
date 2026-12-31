# BMU27E preliminary SoC review

[Custom BMS Documentation](https://docs.google.com/document/d/1Cz0CFRHnLFvwyLibJwb776Lg-ARdcOt_ipbmmXHkAbE/edit) lists SoC under slow jobs and telemetry. The [current-sense branch](https://github.com/UCR-FSAE/bmu27E/tree/001f4ade1076f6b2493f82c3c9bc859ff5c4932d) currently reads a ten-sample moving average in loop(). This follows the standalone Coulomb counter proposed in the December SoC discussion.

## Proposed placement

The adapter accepts any reading with averageA and disconnectFault. The example assumes the current-sense branch has been integrated.

~~~cpp
#include "soc_bmu.h"
static SocEstimator soc;

// In setup, with verified values. Check the return value before publishing.
// soc.begin(usablePackAh, trustedInitialPct, maxGapMs, positiveIsDischarge);

// After currentFilter.update in loop, using the existing millis() timestamp
const auto status = updateSoc(soc, now, in.current);

// In the slow job, read soc.socPercent(), soc.netDischargedAh() and
// soc.continuous() alongside the latest status and sample age.
~~~

Use fresh readings in chronological order. Duplicate timestamps replace the endpoint with zero elapsed charge. Set the gap limit above measured normal sample jitter. A long interval primes the next interval immediately. A bad sensor requires another valid sample to prime. After either, continuity stays false until begin receives a trusted seed. If sampling stops entirely, the publisher must independently check age. Do not present stale or discontinuous values as valid.

The model assumes unity charge efficiency and a fixed usable Ah capacity. Net Ah continues counting through display saturation. Filtering can delay transients. Compare against measured charge throughput on replay. Check the ADC pin (currently unset), offset, sign and capacity before bench use. No automatic full-charge detection, persistence, voltage correction, CAN encoding or fault decisions are included.
