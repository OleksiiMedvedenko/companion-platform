#pragma once

namespace koko::h3 {
// May Companion look around by itself? Without the PC yes, with the PC only as the owner allows it.
class Aliveness {
public:
    enum class Mode { alone, paired, still }; // alone: never paired since power on
    struct Input {
        Mode mode = Mode::still;
        bool trial = false, tapped = false;       // a trial image waits for a first tap on the screen
        bool connected = false, granted = false;  // the PC's permission, only while connected
    };
    // On every loop pass.
    constexpr bool step(const Input& in) {
        started_ = started_ || in.tapped || !in.trial;
        if (in.mode == Mode::still) return false;
        if (in.mode == Mode::alone) return started_;
        // A lost PC changes nothing: a Stop or the switch in Studio stays in force.
        if (in.connected) allowed_ = in.granted;
        return allowed_;
    }
private:
    bool started_ = false, allowed_ = false;
};
}
