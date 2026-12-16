ifeq ($(OS),Windows_NT)
PYTHON ?= python
else
PYTHON ?= python3
endif

.PHONY: help sdk

help:
	@echo "make sdk  构建并导出截图 SDK 和辅助程序"

sdk:
	$(PYTHON) scripts/export-capture-sdk.py
