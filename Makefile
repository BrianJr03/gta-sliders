# make        "GTA Sliders.elf" (needs PS5_PAYLOAD_SDK; firmware 14.42 needs an SDK from 2026-12-17 or later)
# make test   everything but the console's part, against a made-up game, on this computer
HOST_CC ?= gcc
PYTHON ?= python3
ifdef PS5_PAYLOAD_SDK
include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk
endif
WARN := -std=gnu17 -Wall -Wextra -Werror
CORE := core/body.c core/presets.c core/web.c core/text.c build/page.c
HEADERS := core/body.h core/controls.h core/platform.h core/presets.h core/text.h core/web.h

GTA\ Sliders.elf: $(CORE) $(HEADERS) ps5/main.c ps5/kmem.c
	$(CC) $(WARN) -O2 -Icore -o "$@" $(CORE) ps5/main.c ps5/kmem.c -lkernel_sys

build/page.c: web.html tools/embed.py
	mkdir -p build
	$(PYTHON) -I tools/embed.py web.html $@

build/test_body: tests/test_body.c $(CORE) $(HEADERS)
	$(HOST_CC) $(WARN) -g -O1 -fsanitize=address,undefined -Icore -o $@ tests/test_body.c $(CORE) -lm

test: build/test_body
	./build/test_body

clean:
	rm -rf build "GTA Sliders.elf"
.PHONY: test clean
