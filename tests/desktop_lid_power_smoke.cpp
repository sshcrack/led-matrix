#include "../src_desktop/lid_power.h"

using namespace desktop_app::detail;

int main()
{
    static_assert(parse_lid("open") == Lid::Open);
    static_assert(parse_lid("closed") == Lid::Closed);
    static_assert(parse_lid("unavailable") == Lid::Unknown);

    LidPower power;
    if (power.observe(Lid::Unknown, true) || power.observe(Lid::Open, true))
        return 1;
    if (power.observe(Lid::Closed, true) != false || power.observe(Lid::Closed, true))
        return 2;
    if (power.observe(Lid::Unknown, true) || power.observe(Lid::Open, true) != true)
        return 3;
    if (power.observe(Lid::Closed, false) || power.observe(Lid::Open, true))
        return 4;
    if (LidPower{}.observe(Lid::Closed, true) != false)
        return 5;
    return 0;
}
