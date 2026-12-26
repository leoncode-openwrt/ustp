# LeonCode USTP

OpenWrt STP/RSTP daemon with reviewed LeonCode fixes and regression tests.
See [LEONCODE.md](LEONCODE.md) for the shared router and access-point source,
patch history and verification limits.

Packages and automated release builds: [leoncode-openwrt/packages](https://github.com/leoncode-openwrt/packages).

## Controller handoff

The LeonCode fork allows three seconds for a replacement during an orderly
restart on netifd-managed bridges. A permanent stop requests netifd takeover.
See [shutdown behavior and limits](LEONCODE.md#orderly-restart-and-permanent-stop)
and the [OpenWrt regression](tests/openwrt/README.md).

Further upstream work includes coordination across redundant links, loss of
the control bus, abrupt process death and explicit policy for manual bridges.
