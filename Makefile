# Build the demo with MinGW-w64 (32-bit).
#
#   macOS        : brew install mingw-w64
#   Debian/Ubuntu: sudo apt install mingw-w64
#   Windows      : MSYS2 (set CC=gcc)

CC      := i686-w64-mingw32-gcc
CFLAGS  := -O2 -Wall
# --kill-at strips the stdcall @N suffix so the export names match
LDFLAGS := -Wl,--kill-at -static-libgcc
OUT     := build

all: $(OUT)/hello.exe $(OUT)/version.dll

$(OUT):
	@mkdir -p $(OUT)

$(OUT)/hello.exe: src/hello.c | $(OUT)
	$(CC) $(CFLAGS) -o $@ $< -lversion

$(OUT)/version.dll: src/proxy_version.c | $(OUT)
	$(CC) $(CFLAGS) -shared -o $@ $< $(LDFLAGS)

clean:
	rm -rf $(OUT)

.PHONY: all clean
