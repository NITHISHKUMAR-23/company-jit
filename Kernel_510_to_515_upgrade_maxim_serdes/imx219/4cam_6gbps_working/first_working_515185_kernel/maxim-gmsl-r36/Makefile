# SPDX-License-Identifier: GPL-2.0
#
# Maxim GMSL2 SerDes drivers - out-of-tree build for Jetson Linux R36.x (kernel 5.15)
#
# Usage (from this directory):
#   make KERNEL_SRC=<built kernel tree> CROSS_COMPILE=<toolchain prefix>
#   make KERNEL_SRC=... CROSS_COMPILE=... INSTALL_MOD_PATH=<rootfs> modules_install

ifneq ($(KERNELRELEASE),)
# ---------------- kbuild part ----------------

# Local copy of <linux/i2c-atr.h> (not present in 5.15).
ccflags-y += -I$(src)/include

# I2C Address Translator, backported from Linux 6.6 (mainline since 6.6).
obj-m += i2c-atr.o

max_serdes_all-objs := max_ser.o max_des.o max_serdes.o
obj-m += max_serdes_all.o

obj-m += max96717.o
obj-m += max96724.o
obj-m += max9296a.o
obj-m += max9295d.o

# Only built if you copy max_aggregator.c into this directory.
ifneq ($(wildcard $(src)/max_aggregator.c),)
obj-m += max_aggregator.o
endif

else
# ---------------- top-level part ----------------

ARCH          ?= arm64
KERNEL_SRC    ?= $(CURDIR)/../kernel/kernel-jammy-src
PWD           := $(CURDIR)

all modules:
	$(MAKE) -C $(KERNEL_SRC) ARCH=$(ARCH) M=$(PWD) modules

modules_install:
	$(MAKE) -C $(KERNEL_SRC) ARCH=$(ARCH) M=$(PWD) INSTALL_MOD_DIR=updates/maxim-gmsl modules_install

clean:
	$(MAKE) -C $(KERNEL_SRC) ARCH=$(ARCH) M=$(PWD) clean

.PHONY: all modules modules_install clean
endif
