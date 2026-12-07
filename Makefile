.PHONY: all build test clean distclean

all: build

build:
	./build.sh

test:
	bash ./projects/RGOS/tests/run.sh

clean:
	rm -rf ./work ./out

distclean: clean
	rm -rf ./.cache
