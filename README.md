# Anvil

Classic BPF (cBPF) assembler.

## CLI

```sh
anvil-asm [options] <file>
anvil-asm [options] -
```

Read assembly from a file, or from standard input with `-`:

```sh
anvil-asm examples/udp_packet_filter.s
cat examples/udp_packet_filter.s | anvil-asm -
```

### Options

| Option | Description |
| --- | --- |
| `-o <file>` / `--output <file>` | Write the raw 8-byte `sock_filter` instructions to a file. No header is added. |
| `-r` / `--array` | Print a C `struct sock_filter` array. |
| `-h` / `--hex` | Print a hexadecimal dump with offsets and ASCII data. |
| `-s <level>` / `--opt <level>` | `0` or `O0` leaves the program unchanged; `1` or `O1` runs optimization. |
| `-p <profile>` / `--profile <profile>` | `soc` or `socket` uses socket-filter rules (default). `sec` or `seccomp` enables seccomp rules. |
| `-c` / `--check` | Parse and validate only; do not produce output. |
| `-q` / `--quiet` | Suppress warning diagnostics. Errors are always printed. |
| `--version` | Print the executable name and library version. |
| `--help` | Print usage. |

With none of `-o`, `-r`, or `-h`, Anvil prints the `bpf_asm` text format:

```text
COUNT,code jt jf k,code jt jf k,...
```

### Exit codes

- `0`: success
- `1`: assembly or validation error
- `2`: invalid arguments or input/output file failure

### Diagnostics

Errors and warnings include a source location when available, followed by the source line and caret:

```text
file.s:line:column: error: message
 1 | source text
   |     ^
```

Messages without a source column are reported as program-level errors.

## Assembly notes

- Comments begin with `;`.
- Mnemonic and instruction names are case-insensitive in lexer/parser processing.
- Labels are defined by a name followed by `:` and jumps must move forward.
- Decimal immediates use plain numbers or `#number`, for example `#6`.
- Hexadecimal immediates use `0x...`, for example `0x0800`.
- `#0x...` is not a valid hexadecimal form.
- Hex values are not treated as signed values; use a negative decimal value with `-` when the syntax permits it.
- Extensions can be written as `#proto`, `#len`, `#type`, and similar names. Extension names are case-insensitive.
- `len` is also accepted as an unprefixed keyword.
- An extension name without `#` is interpreted as a label or identifier instead of an extension.
- Seccomp profiles only accept the restrictions described by the validator, including aligned `ld [k]` packet-data offsets and `len` as the only supported extension.
- `ldxb [k]` and `ldxb 4*([k] & 0xF)` support the MSH/addressing form where the assembler allows it.

## Production build

CMake builds the optimized `anvil-asm` production executable. The executable and headers are header-only; no library `.so` or `.a` is built.

```sh
cmake -S . -B build
cmake --build build
```

The output is `build/anvil-asm`.

Build explicitly in Release mode if required by your CMake frontend:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

The production target is tuned with `-O3`, native tuning, and link-time optimization.

## Install

Install the CLI:

```sh
cmake --install build --prefix /usr/local
```

Install headers only:

```sh
cmake --build build --target lib
```

By default, `make lib` installs headers under `<prefix>/include/anvil`. Set the prefix during CMake configuration:

```sh
cmake -S . -B build -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build build --target lib
```

The prefix may require elevated privileges for paths such as `/usr/local`.

## Debug build and tests

The Makefile in `src/` is reserved for debug CLI and tests. It uses `fmt` only for test executables.

```sh
cd src
make cli-debug
```

This creates `src/bin/anvil-asm` with `-O0 -g`.

Compile all tests:

```sh
cd src
make test
```

Run the test executables from `src/bin`:

```sh
./bin/lexer
./bin/parser
./bin/validator
./bin/optimizer
./bin/encoders
```

`make all` builds both the tests and the debug CLI.

## Assembler library wrapper

The assembler library wrapper provides a C API for embedding the Anvil assembler in other applications. See [API](LIB_API.md) for details.
