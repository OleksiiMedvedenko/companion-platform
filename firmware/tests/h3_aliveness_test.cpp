// When KoKo may look around by itself, with and without the PC.
#include "../h3-stable/Aliveness.hpp"
#include <cassert>
#include <cstdio>
using namespace koko::h3;
using Mode = Aliveness::Mode;

int main() {
    { // An accepted image starts right after power on, a trial after the first tap.
        Aliveness accepted, trial;
        assert(accepted.step({Mode::alone}));
        assert(!trial.step({Mode::alone, true}) && trial.step({Mode::alone, true, true}) && trial.step({Mode::alone, true}));
    }
    { // Pairing ends it until the owner activates KoKo.
        Aliveness life;
        assert(life.step({Mode::alone}) && !life.step({Mode::still}) && !life.step({Mode::paired}));
        assert(!life.step({Mode::paired, false, false, true}) && life.step({Mode::paired, false, false, true, true}));
        // The PC goes away: KoKo stays alive. Back again: only after a new activation.
        assert(life.step({Mode::paired}) && !life.step({Mode::paired, false, false, true}) && !life.step({Mode::paired}));
    }
    { // Stop or the switch in Studio also holds without the PC, and after a local Stop nothing starts.
        Aliveness life;
        assert(life.step({Mode::paired, false, false, true, true}) && !life.step({Mode::paired, false, false, true}));
        assert(!life.step({Mode::paired}) && !life.step({Mode::still, false, true, true, true}));
    }
    std::puts("aliveness");
}
