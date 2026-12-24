#!/bin/sh
# Hook the Maxim GMSL drivers into NVIDIA's top-level source/Makefile.
# Usage: sh add_maxim.sh <path to Makefile>
set -e
MK="$1"
[ -f "$MK" ] || { echo "Makefile not found: $MK"; exit 1; }
grep -q '^maxim-gmsl:' "$MK" && { echo "Already patched: $MK"; exit 0; }
cp "$MK" "$MK.bak"

sed -i \
  -e 's/^\(modules: .*\)$/\1 maxim-gmsl/' \
  -e 's/^\(modules_install: .*\)$/\1 maxim-gmsl/' \
  -e 's/^\(clean: .*\)$/\1 maxim-gmsl/' \
  -e 's/^\(\.PHONY : .*\)$/\1 maxim-gmsl/' \
  "$MK"

cat >> "$MK" <<'EOF'

# ---- Maxim GMSL2 SerDes drivers (out-of-tree) ----
MAXIM_GMSL_DIR ?= $(MAKEFILE_DIR)/maxim-gmsl-r36
MAXIM_GMSL_GOAL := $(if $(filter modules_install,$(MAKECMDGOALS)),modules_install,$(if $(filter clean,$(MAKECMDGOALS)),clean,modules))

maxim-gmsl:
	@if [ ! -d "$(MAXIM_GMSL_DIR)" ] ; then \
		echo "Directory $(MAXIM_GMSL_DIR) is not found, exiting.."; \
		false; \
	fi
	@echo   "================================================================================"
	@echo   "make $(MAXIM_GMSL_GOAL) - maxim-gmsl ..."
	@echo   "================================================================================"
	$(MAKE) -j $(NPROC) ARCH=arm64 \
		-C $(KERNEL_OUTPUT) \
		M=$(MAXIM_GMSL_DIR) \
		INSTALL_MOD_DIR=updates/maxim-gmsl \
		$(MAXIM_GMSL_GOAL)
EOF
echo "Patched $MK (backup: $MK.bak)"
