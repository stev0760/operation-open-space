// The four doors to the system as one value, borrowed from the app (ADR 0018). Portable.
#pragma once

namespace is {

class Clock;
class Calendar;
class InputState;
class DialogDoor;

struct Doors {
    Clock* clock = nullptr;
    Calendar* calendar = nullptr;
    InputState* input = nullptr;
    DialogDoor* dialogs = nullptr;
};

}  // namespace is
