CC ?= cc
CFLAGS ?= -O2 -Wall -Wno-misleading-indentation

all: html kagibako kagibako-flash

html:
	python3 build.py

kagibako: c/kagibako.c
	$(CC) $(CFLAGS) $< -lsodium -o $@

kagibako-flash: c/kagibako_flash.c
	$(CC) $(CFLAGS) $< -lsodium -o $@

test: all
	python3 tests/e2e.py

clean:
	rm -f kagibako kagibako-flash
