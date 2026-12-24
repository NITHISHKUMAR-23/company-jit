# Maxim GMSL2 SerDes drivers – Jetson Linux R36.x (kernel 5.15) port

Out-of-tree module build. Produces: `i2c-atr.ko`, `max_serdes_all.ko`,
`max96717.ko`, `max96724.ko`, `max9296a.ko` (+ `max_aggregator.ko` if you add
`max_aggregator.c` to this directory).

## Build (on the host)

```sh
cd ~/testing_jetson_gmsl/Linux_for_Tegra/source
cp -r /path/to/maxim-gmsl .            # this directory

export CROSS_COMPILE=$HOME/testing_jetson_gmsl/aarch64--glibc--stable-2022.08-1/bin/aarch64-buildroot-linux-gnu-

# The kernel must be built first (needs .config + Module.symvers):
make -C kernel                          # skip if already built

cd maxim-gmsl
make KERNEL_SRC=$PWD/../kernel/kernel-jammy-src
```

If you built the kernel with `nvbuild.sh -o kernel_out`, point `KERNEL_SRC`
at the directory inside `kernel_out` that contains `Module.symvers`.

## Install

Into the rootfs before flashing:

```sh
sudo -E make KERNEL_SRC=... INSTALL_MOD_PATH=$HOME/testing_jetson_gmsl/Linux_for_Tegra/rootfs modules_install
```

Or on a running board: copy the `.ko` files to
`/lib/modules/$(uname -r)/updates/maxim-gmsl/`, then `sudo depmod -a`.

Load order is resolved by depmod: i2c-atr -> max_serdes_all -> chip drivers.

## Device tree

The I2C ATR is upstream's (v6.6). It expects, on the deserializer node:

- `i2c-alias-pool = <...>;` – the alias addresses handed out to remote devices
- an `i2c-atr { i2c@N { reg = <N>; ... }; }` child node, one bus per GMSL link

If your R35.3.1 tree used a different i2c-atr backport with different DT
conventions, compare against your R35 overlay before flashing.
