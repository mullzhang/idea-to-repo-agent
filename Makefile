PREFIX ?= $(HOME)/.local

.PHONY: install test
.build/idea: idea.swift
	mkdir -p .build
	swiftc -swift-version 6 -parse-as-library -module-cache-path .build/cache -o $@ $<

install: .build/idea
	install -d "$(PREFIX)/bin"
	install -m 755 $< "$(PREFIX)/bin/idea"

test: .build/idea
	swiftc -swift-version 6 -parse-as-library -module-cache-path .build/cache -D TEST -o .build/idea-test idea.swift
	python3 -B -m unittest -v
