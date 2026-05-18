.PHONY: all help install build upload clean monitor

DEVICE ?= /dev/ttyACM0

all: build

help:
	@echo "Usage:"
	@echo "  make install          - Install dependencies (create venv, install PlatformIO)"
	@echo "  make build           - Build firmware"
	@echo "  make upload DEVICE=/dev/ttyUSB0 - Upload to device (default: /dev/ttyACM0)"
	@echo "  make monitor         - Open serial monitor"
	@echo "  make clean           - Clean build artifacts"

install:
	python3.12 -m venv venv
	. venv/bin/activate && pip install --upgrade pip
	. venv/bin/activate && pip install platformio tio

build:
	. venv/bin/activate && pio run

upload:
	. venv/bin/activate && pio run --target upload --upload-port $(DEVICE)

fsupload:
	. venv/bin/activate && pio run --target uploadfs

monitor:
	@stty -F $(DEVICE) 115200 raw -echo -echoe -echok icanon min 1 time 2
	@cat $(DEVICE)

clean:
	. venv/bin/activate && pio run --target clean
	rm -rf .pio
