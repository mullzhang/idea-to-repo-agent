PREFIX ?= $(HOME)/.local
SWIFTFLAGS = -swift-version 6 -parse-as-library -module-cache-path .build/cache -import-objc-header LineEditor.h -ledit

.PHONY: install test
.build/idea: idea.swift LineEditor.h Makefile
	mkdir -p .build
	swiftc $(SWIFTFLAGS) -o $@ $<

install: .build/idea
	install -d "$(PREFIX)/bin"
	install -m 755 $< "$(PREFIX)/bin/idea"

test: .build/idea
	swiftc $(SWIFTFLAGS) -D TEST -o .build/idea-test idea.swift
	python3 -B -m unittest -v
