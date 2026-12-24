# Home detection

The panel can notice when the registered phones leave the home network and turn itself off
until the first one returns. It is off by default. Settings: web UI, Integrations page,
**Home detection**.

## Setting it up

1. Switch it on and add your phones: **Add this device** on the phone itself, or **Find devices**.
2. Let it run for a few days. For each phone it lists when it was out of sight for 5 minutes or
   longer. Compare this with when you were really out; some phones sleep deeply.
3. Set a waiting time above the longest false gap (20 minutes is the default) and switch on
   **Turn the panel off when nobody is home**.

Phones use a private Wi-Fi address. It must stay the same for the home network: on iPhones set
*Private Wi-Fi Address* to *Fixed*, on Android leave *randomised MAC* on its per-network default.
Otherwise the phone has to be added again.

## Rules

- Somebody counts as home until **every** phone was missing for the whole waiting time. One
  answer from one phone ends the absence at once (the panel looks every 5 s while away).
- Only time in which the router answered counts, so a network outage is not absence. After a
  restart the waiting time starts again.
- The power switch wins: a panel switched on while nobody is home stays on until somebody has
  returned and left again, and a panel switched off by hand stays off when somebody returns.
- A schedule still decides when the panel may be on, but does not light it for an empty home.
- **Guests** keeps the panel on for 24 hours without any registered phone.

## How it works

`src_matrix/presence/` runs one thread, idle unless the feature is on. Once a minute it sends a
one-byte UDP datagram to each phone and the router. The kernel then asks for the address (ARP),
which the Wi-Fi chip of a sleeping phone usually still answers, and `/proc/net/arp` shows whether
it did. No root rights and no processes are needed. If a phone's address is unknown or nobody is
home, it also asks all 254 addresses of the network every 5 minutes.

`Tracker` makes the decision without clocks or I/O. The result is a flag in `MainConfig` next to
the saved power state (`set_nobody_home()`), so it is never written to `config.json`.

API: `GET /presence` (settings, phones, gaps), `POST /presence` with any of `enabled`, `control`,
`away_minutes` (5–240), `guest_hours` (0–336) and `phones` (`[{mac, name}]`), and
`POST /presence/scan`, whose result appears in `devices`.

## Privacy

Everything stays on the Pi: the phones in `config.json`, the gaps of the last 7 days in
`presence_history.json`. Neither is part of diagnostics. Removing a phone deletes its history.
Names in the device search come from the DNS server the Pi uses, normally the router.

## Limits

- A wired Pi cannot tell "the Wi-Fi is down" from "all phones left" while the router answers.
- Only IPv4, and only the /24 around the router is searched.
