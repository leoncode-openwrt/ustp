# OpenWrt restart regression

Run this only in a disposable, isolated x86-64 OpenWrt guest. The test
uses the real kernel bridge, netifd, ubusd, bridge-stp and ustpd. It
controls SIGTERM and startup directly so the gap can be reproduced
without depending on procd scheduling. The interface is a dummy link.
The observer counts outgoing BPDUs, including kernel frames.

1. Prepare an OpenWrt 25.12.5 x86-64 rootfs in a temporary directory.
   Add the matching kmod-dummy module and install the built daemon and
   executable helper into sbin. Compile observe.c with the target SDK and
   place it at /observe in the guest. Install lab-init at /lab-init with
   mode 0755.
2. Build an ext4 image with mkfs.ext4 -d from that directory. Use the
   corresponding generic kernel with the following QEMU arguments.

```sh
qemu-system-x86_64 -M pc -cpu max -m 256M -nographic -nodefaults \
  -nic none -monitor none -serial stdio -no-reboot -kernel "$kernel" \
  -drive "file=$image,format=raw,if=ide,snapshot=on" \
  -append 'console=ttyS0,115200 root=/dev/sda rw rootwait init=/lab-init panic=1'
```

3. Require VM_SUCCESS on the console. The old daemon should fail after
   RESTART with a version 0 frame. The fixed daemon must preserve forwarding
   and blocking during separate gaps. An older watch must not reset the
   bridge during a later gap. STOP requires kernel takeover and an actual
   version 0 configuration BPDU. RECOVERY requires version 2 again.

This test covers a local sender. It cannot determine the migration state
of a physical switch, prove loop safety in a redundant network or guarantee
that every service manager restarts the daemon within three seconds.
