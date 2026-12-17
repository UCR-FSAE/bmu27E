#pragma once

#include <stdint.h>
#include "current_sense.h"

struct Inputs {
    CurrentReading current; // access via float `~.current.averageA` and bool `~.current.disconnectFault`
};

struct Outputs {

};
