.DEFAULT_GOAL := image

PROJECT_DIR := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
BUILDROOT_DIR ?= $(PROJECT_DIR)/buildroot
OUTPUT_DIR ?= $(PROJECT_DIR)/rpi5-build
BUILDROOT_REPOSITORY ?= https://gitlab.com/buildroot.org/buildroot.git
BUILDROOT_TAG := 2026.08.2
BUILDROOT_COMMIT := cd8011d7c9965e1bcfc9c18d4272943f9c333b68

BUILDROOT := $(abspath $(BUILDROOT_DIR))
OUT := $(abspath $(OUTPUT_DIR))
BR_ARGS := -C "$(BUILDROOT)" O="$(OUT)" BR2_EXTERNAL="$(PROJECT_DIR)/br2-external"

ifneq ($(WSL_DISTRO_NAME),)
export PATH := /usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
endif

.PHONY: all help setup defconfig image rebuild linux-reconfigure uboot-reconfigure

all: image

help:
	@printf '%s\n' \
	    'make setup              Clone or verify the pinned Buildroot version' \
	    'make image              Build the SD image (default)' \
	    'make defconfig          Reload the project Buildroot configuration' \
	    'make rebuild            Rebuild sensor-hub and regenerate the image' \
	    'make linux-reconfigure  Rebuild Linux with the project kernel configuration' \
	    'make uboot-reconfigure  Rebuild U-Boot with the project boot configuration' \
	    'See ./getimage --help for optional Wi-Fi and SSH provisioning.'

setup:
	@if [ ! -e "$(BUILDROOT)" ]; then \
	    git -c advice.detachedHead=false clone --depth 1 --branch "$(BUILDROOT_TAG)" \
	        -- "$(BUILDROOT_REPOSITORY)" "$(BUILDROOT)" || exit 1; \
	fi
	@test -e "$(BUILDROOT)/.git" || { \
	    printf '%s\n' 'BUILDROOT_DIR already exists and is not a Git checkout.' >&2; \
	    exit 1; \
	}
	@revision=$$(git -C "$(BUILDROOT)" rev-parse HEAD) && \
	    [ "$$revision" = "$(BUILDROOT_COMMIT)" ] || { \
	        printf 'Expected Buildroot %s at %s.\n' "$(BUILDROOT_TAG)" "$(BUILDROOT)" >&2; \
	        exit 1; \
	    }

$(OUT)/.config: | setup
	+$(MAKE) $(BR_ARGS) sensor_hub_defconfig

defconfig: setup
	+$(MAKE) $(BR_ARGS) sensor_hub_defconfig

image: $(OUT)/.config
	+$(MAKE) $(BR_ARGS)
	@printf 'Image ready: %s\n' "$(OUT)/images/sdcard.img"

rebuild: $(OUT)/.config
	+$(MAKE) $(BR_ARGS) sensor-hub-rebuild
	+$(MAKE) $(BR_ARGS)
	@printf 'Image ready: %s\n' "$(OUT)/images/sdcard.img"

linux-reconfigure: $(OUT)/.config
	+$(MAKE) $(BR_ARGS) linux-reconfigure

uboot-reconfigure: $(OUT)/.config
	+$(MAKE) $(BR_ARGS) uboot-reconfigure
