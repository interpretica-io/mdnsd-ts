# mdnsd-ts — OpenWrt umdns (mdnsd) security test suite

A [Test Environment](https://ts-factory.io/) suite for the OpenWrt
mDNS/DNS-SD responder [openwrt/mdnsd](https://github.com/openwrt/mdnsd)
(the `umdns` daemon). It drives the real, sanitiser-instrumented daemon and
guards it against regressions. Every audit is paired with a known-bad
control, so a regression is actually caught rather than assumed absent.

> The suite directory is still named `umdns-ts/` internally (the daemon's
> binary name); the repository is `mdnsd-ts` to match the upstream project.

## Test groups

- **fuzz** — replays the libFuzzer + ASan corpora of three parser/cache
  harnesses. A run passes only if no sanitiser fires.
- **hardening** — asserts the two cache anti-exhaustion invariants: a hostile
  TTL is clamped to `CACHE_TTL_MAX`, and the record count stays under
  `cache_entries_max`. A/B against a control build with the guards removed.
- **lifecycle** — drives the live daemon in a throwaway network namespace
  through two time and state dependent defects that packet fuzzing cannot
  reach (the fuzz harnesses stub sockets, interfaces, reloads and timers):
  - `sock_reload` — a transient UDP/5353 conflict leaves a stale socket fd in
    the shared per-type slot, so IPv4 mDNS never recovers after a reload.
  - `name_conflict` — a single forged mDNS reply for the host name makes the
    daemon abandon its name for good instead of renaming (RFC 6762 Section 9).

Both lifecycle defects are real bugs found with this suite. The fixes are on
the branches `fix/interface-socket-fd-leak` and `fix/hostname-conflict-rename`
of [interpretica-io/mdnsd](https://github.com/interpretica-io/mdnsd); the
scenario drivers and the patches are under `umdns-ts/lifecycle/poc/`.

## Prerequisites

- `test-environment` cloned alongside this repo:
  `git clone https://github.com/ts-factory/test-environment ../test-environment`
- The daemon and fuzz fixtures on the lab host, referenced by environment
  variables with sensible defaults (see `scripts/run.sh`):
  - `UMDNS_TS_BUILD` (default `$HOME/aob/umdns-fuzz`) — fuzz and hardening checkers.
  - `UMDNS_TS_LIBS` (default `$HOME/aob/libubox/b`) — their shared libraries.
  - `UMDNS_TS_POC` (default `$HOME/aob/umdns-real`) — the lifecycle PoC scripts
    and the `umdns-asan` / `umdns-fixed-asan` daemons.
- The lifecycle group needs passwordless `sudo ip netns`. Where that, or a
  fixture, is missing, the group is skipped rather than failed.

## Running

```
./scripts/run.sh guess --cfg=localhost      # native
./scripts/html-log.sh                       # render the HTML log with MI charts
```

A green run is 15 passed as expected, 4 failed as expected (the known-bad
controls), and 0 unexpected.

## License

Copyright (C) 2025-2026 Interpretica Unipessoal Lda. See LICENSE.

## Authors
- Maxim Menshikov — <maxim.menshikov@interpretica.io>
