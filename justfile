build:
    meson setup builddir --buildtype debug || meson configure builddir --buildtype debug
    meson compile -C builddir

release:
    meson setup builddir-release --buildtype release || meson configure builddir-release --buildtype release
    meson compile -C builddir-release

run: build
    ./builddir/compiler/adam build examples/main.atm -o builddir/atom-example
    status=0; ./builddir/atom-example || status=$?; test $status -eq 10

test: build
    meson test -C builddir --print-errorlogs

check: build
    ./builddir/compiler/adam check examples/main.atm

fmt:
    nix fmt

clean:
    rm -rf builddir builddir-release

install: build
    meson install -C builddir
