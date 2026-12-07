.PHONY: check packages iso boot-test
BOOT_MODE ?= bios
check:
	bash build.sh --check
packages:
	bash scripts/build-dependencies.sh
iso:
	sudo bash build.sh
boot-test:
	bash scripts/boot-test.sh "$(ISO)" "boot-logs/$(BOOT_MODE)" "$(BOOT_MODE)"
