# Assembler Library Wrapper

Include the public umbrella header:

```cpp
#include <anvil/anvil>
```

## Basic usage

```cpp
#include <iostream>
#include "anvil/anvil"

int main() {
    anvil_asm assembler;
    assembler.settings().so_profile = anvil::s::profile::SOCKET_FILTER;
    assembler.settings().optimization = anvil_asm::opt_level::O1;

    if (!assembler.assemble("ld [12]\nret #0xffffffff\n")) {
        for (const auto& entry : assembler.logs()) {
            std::cerr << entry.msg << '\n';
        }
        return 1;
    }

    for (const anvil::s::sock_filter& instruction : assembler.program()) {
        // Use the encoded classic BPF instruction.
    }

    return 0;
}
```

The wrapper performs the complete assembly pipeline:

1. Lexing
2. Parsing
3. Optional validation
4. Optional optimization
5. Encoding

> `anvil_asm`, a short alias for `anvil::s::Assembler`.

```cpp
using anvil_asm = anvil::s::Assembler;
```

## Construction

### Default constructor

```cpp
anvil_asm assembler;
```

The default configuration uses socket-filter validation, optimization level `O0`, and stops after encoding.

### Constructor with configuration

```cpp
anvil::s::Assembler::config config;
config.so_profile = anvil::s::profile::SECCOMP;
config.optimization = anvil::s::opt_level::O1;

anvil_asm assembler(config);
```

Configuration can also be changed after construction:

```cpp
assembler.settings().warnings = false;
```

## Configuration

```cpp
struct config {
    profile   so_profile;
    opt_level optimization;
    stage     stop_after;
    bool      validate;
    bool      warnings;
    bool      warnings_as_errors;
};
```

### `so_profile`

Selects the validation rules:

- `anvil::s::profile::SOCKET_FILTER` — default socket-filter rules
- `anvil::s::profile::SECCOMP` — seccomp-specific restrictions

### `optimization`

- `anvil_asm::opt_level::O0` — encode the source as written
- `anvil_asm::opt_level::O1` — run the optimizer until it makes no further changes

### `stop_after`

Stops the pipeline after a named stage:

- `anvil_asm::stage::lex`
- `anvil_asm::stage::parse`
- `anvil_asm::stage::validate`
- `anvil_asm::stage::optimize`
- `anvil_asm::stage::encode`

The default is `encode`. This option is useful when callers need only the lexer, AST, or validation result.

For example, to stop after parsing:

```cpp
assembler.settings().stop_after = anvil_asm::stage::parse;
assembler.assemble("ld [12]\nret #0\n");

const anvil::s::instructions_t& ast = assembler.instructions();
const anvil::s::symtab_t& symbols = assembler.symtab();
```

Stopping earlier than encoding means `program()` will remain empty.

### `validate`

Set `validate` to `false` to skip the validator:

```cpp
assembler.settings().validate = false;
```

This is intended for source that was validated previously. It bypasses profile and range validation in the wrapper pipeline.

### `warnings`

Set `warnings` to `false` to remove warning entries from `logs()`:

```cpp
assembler.settings().warnings = false;
```

### `warnings_as_errors`

Set `warnings_as_errors` to `true` to convert warnings into errors:

```cpp
assembler.settings().warnings_as_errors = true;
```

A converted warning is included in `errc()` and makes `ok()` return `false`.

## Assembly methods

### Assemble source text

```cpp
bool assemble(std::string_view text) noexcept;
```

Resets the result and logs from the previous assembly, stores the source text, runs the pipeline, and returns `true` if no error is present.

### Assemble an input stream

```cpp
bool assemble(std::istream& input) noexcept;
```

Reads the complete stream into the wrapper and runs the pipeline.

```cpp
#include <fstream>

std::ifstream source("program.s", std::ios::binary);
anvil_asm assembler;

if (!assembler.assemble(source)) {
    // Inspect assembler.logs().
}
```

## Result methods

### `ok()`

```cpp
bool ok() const noexcept;
```

Returns `true` when `logs()` contains no error entries.

This method comes from `BaseObj`.

### `errc()`

```cpp
uint32_t errc() const noexcept;
```

Counts error entries across all pipeline stages.

### `warnc()`

```cpp
uint32_t warnc() const noexcept;
```

Counts warning entries that remain in `logs()`.

### `logs()`

```cpp
const anvil::s::logs_t& logs() const noexcept;
```

Returns all collected stage logs in pipeline order.

Each log entry contains:

- `type` — `log_type::ERROR`, `WARNING`, or `OK`
- `pos` — source line and column
- `msg` — diagnostic text

A zero column is typically a program-level diagnostic rather than a source-positioned diagnostic.

### `program()`

```cpp
const std::vector<anvil::s::sock_filter>& program() const noexcept;
```

Returns encoded instructions after a successful run through the encoder.

It is empty if an earlier stage fails or `stop_after` stops the pipeline before encoding.

### `bytes()`

```cpp
std::vector<unsigned char> bytes() const noexcept;
```

Returns the encoded program as raw machine-byte data. `sock_filter` entries are copied in this machine's native byte order, as expected for a kernel `SO_ATTACH_FILTER` operation.

```cpp
std::vector<unsigned char> raw = assembler.bytes();
```

### `instructions()`

```cpp
const anvil::s::instructions_t& instructions() const noexcept;
```

Returns the parsed instruction AST, including changes made by the optimizer if optimization ran.

### `symtab()`

```cpp
const anvil::s::symtab_t& symtab() const noexcept;
```

Returns the parser symbol table containing labels and their positions.

### `text()`

```cpp
const std::string& text() const noexcept;
```

Returns the source text passed to the last assembly operation. Diagnostic positions refer to this text.

## Reusing an assembler

Calling `assemble()` resets logs, source text, AST, symbol table, and encoded program from the previous run. Settings are preserved.

```cpp
anvil_asm assembler;

assembler.assemble("ld [12]\nret #0\n");
// Results for the first source.

assembler.assemble("ld [23]\nret #0\n");
// Previous results are cleared; settings remain unchanged.
```

## Version macro

The public header declares `__ANVIL_VERSION__` with the library version:

```cpp
static_assert(__ANVIL_VERSION__[0] != '\0');
std::cout << __ANVIL_VERSION__;
```
