#include <shared/common/desktop_control_protocol.h>
#include <shared/matrix/server/desktop_hub.h>

#include <cstdint>
#include <iostream>

namespace {
Server::DesktopHub hub;

bool expect_owner(std::uint64_t expected, const char *label)
{
    const auto actual = hub.producer_owner();
    if (actual == expected)
        return true;
    std::cerr << label << ": expected owner " << expected << ", got " << actual << '\n';
    return false;
}
}

int main()
{
    hub.clear_producers();

    auto change = hub.register_producer(10, "desktop-a");
    if (!change.changed || change.owner != 10 || !expect_owner(10, "first desktop"))
        return 1;

    // A second healthy desktop is a standby controller. Merely connecting must
    // not steal the physical UDP producer role.
    change = hub.register_producer(20, "desktop-b");
    if (change.changed || change.owner != 10 || !expect_owner(10, "second desktop"))
        return 2;

    hub.register_worker(11, "desktop-a");
    hub.register_worker(21, "desktop-b");
    if (!hub.accepts_producer_message(11) || hub.accepts_producer_message(21)) {
        std::cerr << "scene workers were not paired to the elected desktop producer\n";
        return 7;
    }
    const auto initial_targets = hub.producer_targets();
    if (initial_targets.size() != 2 || initial_targets[0] != 10 || initial_targets[1] != 11) {
        std::cerr << "exclusive plugin targets included a standby desktop worker\n";
        return 8;
    }

    // Additional transports from another standby desktop also stay standby.
    change = hub.register_producer(30, "desktop-b");
    if (change.changed || change.owner != 10 || !expect_owner(10, "standby reconnect"))
        return 3;

    // An automatic reconnect from the current logical owner supersedes only its
    // own stale socket immediately.
    change = hub.register_producer(40, "desktop-a");
    if (!change.changed || change.previous_owner != 10 || change.owner != 40
        || !expect_owner(40, "owner reconnect"))
        return 4;
    if (!hub.accepts_producer_message(11) || hub.accepts_producer_message(21)) {
        std::cerr << "owner reconnect lost its paired worker identity\n";
        return 9;
    }

    // Closing the superseded stale transport must not change ownership.
    change = hub.unregister_producer(10);
    if (change.changed || !expect_owner(40, "stale close"))
        return 5;

    // When the active desktop really disconnects, promote a remaining standby.
    change = hub.unregister_producer(40);
    if (!change.changed || change.owner != 30 || !expect_owner(30, "owner close"))
        return 6;
    if (hub.accepts_producer_message(11) || !hub.accepts_producer_message(21)) {
        std::cerr << "worker ownership did not follow promoted desktop\n";
        return 10;
    }

    hub.unregister_worker(11);
    hub.unregister_worker(21);
    hub.unregister_producer(30);
    hub.unregister_producer(20);
    hub.clear_producers();

    // ---- relevance election ----
    hub.clear_producers();
    namespace S = Server;
    hub.register_producer(1, "laptop");
    hub.register_producer(2, "winpc");
    constexpr std::int64_t T = 100000;
    // Equal relevance never moves the sticky owner.
    if (hub.report_relevance(1, 0, T).changed || hub.report_relevance(2, 0, T).changed || !expect_owner(1, "equal relevance"))
        return 20;
    // winpc has audio: it must stay ahead for the hold time before it takes over.
    if (hub.report_relevance(2, 100, T + 1000).changed || !expect_owner(1, "challenger starts"))
        return 21;
    if (hub.report_relevance(2, 100, T + 1000 + Server::DesktopRelevanceHoldMs - 1).changed || !expect_owner(1, "hold not elapsed"))
        return 22;
    // A dip ends the challenge; the clock restarts.
    hub.report_relevance(2, 0, T + 8000);
    hub.report_relevance(2, 100, T + 9000);
    if (hub.report_relevance(2, 100, T + 9000 + Server::DesktopRelevanceHoldMs - 1).changed)
        return 23;
    auto moved = hub.report_relevance(2, 100, T + 9000 + Server::DesktopRelevanceHoldMs);
    if (!moved.changed || moved.previous_owner != 1 || moved.owner != 2 || !expect_owner(2, "takeover"))
        return 24;
    // Reports from unknown connections are ignored; a margin below 20 does not flip.
    if (hub.report_relevance(99, 100, T + 40000).changed)
        return 25;
    hub.report_relevance(1, 90, T + 40000);
    hub.report_relevance(2, 100, T + 40000);
    if (hub.report_relevance(1, 90, T + 60000).changed || !expect_owner(2, "within margin"))
        return 26;
    // A stale owner report counts as 0: the laptop is then clearly ahead.
    hub.report_relevance(1, 100, T + 70000);
    hub.report_relevance(1, 100, T + 70000 + Server::DesktopRelevanceHoldMs + 1);
    if (!expect_owner(1, "stale owner report"))
        return 27;
    // When the owner leaves, the most relevant remaining desktop is promoted,
    // not merely the newest connection (connection 2 is older but scores higher).
    hub.clear_producers();
    hub.register_producer(1, "owner");
    hub.register_producer(2, "busy");
    hub.register_producer(3, "idle-newest");
    hub.report_relevance(2, 80, T + 90000);
    hub.report_relevance(3, 10, T + 90000);
    const auto left = hub.unregister_producer(1, T + 91000);
    if (!left.changed || left.owner != 2)
        return 28;
    hub.clear_producers();

    // A challenger that went silent restarts its hold when it reports again.
    hub.register_producer(1, "legacy");
    hub.register_producer(2, "winpc");
    hub.report_relevance(2, 100, T);
    if (hub.report_relevance(2, 100, T + 30000).changed || !expect_owner(1, "silent challenger"))
        return 30;
    if (!hub.report_relevance(2, 100, T + 30000 + Server::DesktopRelevanceHoldMs).changed)
        return 31;
    hub.clear_producers();

    // An unrelated desktop connecting and leaving does not cancel a challenge.
    hub.register_producer(1, "a");
    hub.register_producer(2, "b");
    hub.report_relevance(1, 0, T);
    hub.report_relevance(2, 100, T);
    hub.register_producer(3, "c");
    hub.unregister_producer(3);
    if (!hub.report_relevance(2, 100, T + Server::DesktopRelevanceHoldMs).changed)
        return 32;
    hub.clear_producers();

    if (DesktopControlProtocol::parse_desktop_relevance("desktop_relevance:42") != 42
        || DesktopControlProtocol::parse_desktop_relevance("desktop_relevance:250") != 100
        || DesktopControlProtocol::parse_desktop_relevance("desktop_relevance:x").has_value()
        || DesktopControlProtocol::parse_desktop_relevance("matrix_enabled:1").has_value()
        || DesktopControlProtocol::desktop_relevance(-5) != "desktop_relevance:0")
        return 29;

    std::cout << "desktop producer ownership stays sticky across competing reconnects\n";
    return 0;
}
