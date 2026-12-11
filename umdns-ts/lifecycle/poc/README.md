# umdns lifecycle PoCs (F1, F2)

These are the scenario drivers behind the `lifecycle` test group. Each drives
the real, sanitiser-instrumented umdns daemon in a throwaway network namespace
and prints `METRIC <key> <value>` + a `VERDICT:` line that the TE test parses.

They run on the engine host (localhost suite) and need passwordless
`sudo ip netns`. The fixtures directory is `UMDNS_TS_POC`
(default `$HOME/aob/umdns-real`) and must contain, alongside these scripts:

- `umdns-asan`       — the current upstream daemon (the control build).
- `umdns-fixed-asan` — the same daemon with the two fixes below applied.
- `build.sh`         — rebuilds both from `$HOME/aob/umdns-src[-fixed]`.

`ubusd` and libubox/libubus are taken from `$HOME/aob/ubus/b` and
`$HOME/aob/libubox/b`.

## F1 — stale socket fd kept after a failed bind (`fix-F1-socket-fd-leak.patch`)

`interface.c:interface_init_socket()` closes the socket whose `bind()` to UDP
5353 failed, but leaves its now-closed fd in the shared per-type slot
`ufd[type].fd`. Linux hands that fd number to the next `socket()` the daemon
opens. On the next interface bring-up (procd calls `ubus call umdns set_config`
on every `interface.*` event), the success-path guard
`if (ufd[type].fd >= 0) return 0;` treats the slot as healthy and never
rebinds — so IPv4 mDNS stays dead for good after a single transient port
conflict, even once the port is free again. Local DoS (CWE-672); trigger is any
unprivileged local process briefly holding 5353 (port > 1024).

`f1_poc.sh`: occupy 5353 (plain bind, no SO_REUSEADDR/REUSEPORT) → start umdns
→ release 5353 → `set_config` reload → check whether umdns is listening on
`0.0.0.0:5353`. `occupy5353.py` is the port holder.
Fix: reset `ufd[type].fd = -1` after `close()`.

## F2 — umdns abandons its own name forever (`fix-F2-hostname-rename.patch`)

`announce.c` `STATE_PROBE_END` calls `cache_host_is_known(mdns_hostname_local)`
~1.35 s after an interface starts; on any cached A/AAAA record for the host's
own name it stops announcing on that interface and never re-arms, instead of
renaming as RFC 6762 §8.1 requires. The check ignores the record's address and
source interface, and the cache is shared and lives up to 75 min, so a single
forged mDNS reply from any LAN host (sent within the probe window before an
interface restart) permanently removes the router's mDNS presence. LAN-side DoS.

`f2_poc.sh`: start umdns → inject (`inject_a.py`) a forged A record for the
host's own `<name>.local` during the probe window → check whether umdns ever
announces its own A record afterwards.
Fix: on conflict, derive a fresh unique name (`<label>-N.local`) and re-probe,
bounded to a few attempts.

## A/B

| build  | binary             | F1 `v4_listening` | F2 `self_announce` |
|--------|--------------------|-------------------|--------------------|
| fixed  | `umdns-fixed-asan` | 1 (holds)         | ≥1 (holds)         |
| control| `umdns-asan`       | 0 (regresses)     | 0 (regresses)      |

The control iterations are expected FAILED in `conf/trc.xml`, proving the audit
can see the regression.
