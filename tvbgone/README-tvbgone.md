# Mortal TV-B-Gone database (integrated)

`mortal_tv_b_gone.h` is the single-header TV power on/off IR code
database integrated into Mortal DIV (IR = HAT Switch 1). It is also
published as its own project:
https://github.com/muhammadnabin/Mortal-TV-B-Gone

- Database entries: **1,630**
- Sendable in a sweep: **Full 1,587** · **Quick 407** · By Brand
  (32 brands). The remaining database entries are not sendable and
  are excluded from sweeps.
- Sweep with a ~210 ms gap, cancellable; stop as soon as the TV
  reacts — a repeated power toggle can turn it back on.
- Licence/attribution per part is retained in the header and
  summarised in the repo `NOTICE` (AGPL-3.0-derived Part 1, CC0 /
  GPL-3.0 Flipper parts, and other credited sources). Do not strip
  those notices when redistributing.
