.PHONY: check packages iso iso-only boot-test
BOOT_MODE ?= bios
check:
	bash build.sh --check
packages:
	bash scripts/build-dependencies.sh
iso:
	bash build.sh
iso-only:
	bash build-iso.sh
boot-test:
	bash scripts/boot-test.sh "$(ISO)" "boot-logs/$(BOOT_MODE)" "$(BOOT_MODE)"
