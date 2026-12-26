# LeonCode USTP maintenance

This repository is a fork of OpenWrt USTP. Original authorship and the complete
patch history are retained. Package builds are coordinated by
[leoncode-openwrt/packages](https://github.com/leoncode-openwrt/packages).

## One shared maintenance line

`main` is the source for routers and access points on every supported architecture.
It includes the `8d50cbac` fixes: forwarding restoration during shutdown, bounded
worker teardown, DSA BPDU reception and the assignment macro correction. There
is no role-specific source selection. Bridge priorities and port roles are runtime
configuration. Historical source lines are preserved with `archive/*` tags.

The common history includes bounded/coalesced worker queues, allocation/socket
cleanup, bridge priority propagation and regression coverage. Commit messages
identify each change. Package builds pin an exact ancestor commit of `main`.

## Orderly restart and permanent stop

On a netifd-managed bridge, the outgoing daemon retains the current kernel
port states through teardown. This avoids opening a blocked link or disabling
a forwarding uplink. Manual bridges and explicit removals retain the previous
forwarding restoration behavior.

A direct stp_init after dropping the ustp object invokes the kernel helper
without a controller. Linux can then send a version 0 BPDU after one hello
interval and cause a peer to select legacy STP. The new daemon still runs
its normal initialization. On orderly exit the old daemon subscribes to
object additions before releasing its name. A short-lived child retains
only the bus connection on current OpenWrt kernels. It cancels the pending
fallback when the name reappears, even if the successor stops again.

After three seconds with no successor, the child requests stp_init only
if the original network.device object is still present and lookup confirms
ustp is absent. If the event subscription or fork fails, the daemon attempts
the checked fallback immediately. Loss of the bus or network manager can
prevent takeover. The last lookup and the invocation are separate operations.
SIGKILL bypasses orderly exit and still requires supervision.

During the grace period the old process does not respond to topology changes.
The delay bounds the wait for a normal restart. It does not guarantee loop
protection during an outage, uninterrupted forwarding during convergence,
or recovery of a switch already in compatibility mode. The first upgrade
from an older daemon still runs that daemon's shutdown logic.

See the [isolated OpenWrt regression](tests/openwrt/README.md).
The tests do not establish hardware boot compatibility or authorize a rollout.
