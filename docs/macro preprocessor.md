# Macro Preprocessor

## Overview

The macro preprocessor is a compilation stage that processes special preprocessor statements before the source reaches the parser.

It currently supports file inclusion through `#include` and is designed to support additional macro operations through JSON-defined grammar rules.

**Location in the compiler pipeline:**

```text
Source → Lexer → Macro Processor → Parser → AST
```

## Configuration

The macro processor is configured through:

`config/C/macro_process_config.json`

Its configuration contains two main sections:

- `grammar`: Defines the syntax of macro statements.
- `properties`: Defines how matched statements should be processed.

For example, the current configuration recognizes:

```c
#include "filename"
```

The filename is captured using the name `file`, which is referenced by the include processor.

## Include Processing

When an include statement is encountered, the macro processor:

1. Extracts the filename from the matched statement.
2. Resolves the path relative to the file containing the include.
3. Checks that the file exists.
4. Detects circular includes.
5. Reads and tokenizes the included file.
6. Recursively processes its macros.
7. Inserts the resulting tokens in place of the include statement.

Nested includes are supported.

## Architecture

The `MacroProcessor` reuses existing compiler components:

| Component | Purpose |
|---|---|
| `Lexer` | Tokenizes included files. |
| `Parser` | Matches macro grammar rules. |
| `PrattParser` | Provides expression parsing support. |
| `CompilerCxt` | Maintains compiler context and file information. |
| `JsonValidator` | Validates macro configuration. |

Macro statements are identified using their starting tokens, avoiding unnecessary grammar matching against every token.

## Integration

The macro processor runs after lexical analysis and before parsing:

```cpp
auto tokens = lexer.run(source);

tokens = marco_processor.run(&tokens);

auto ast = parser.run(&tokens);
```

This ensures that included source code is available to the parser and subsequent compiler stages.

## Current Status

| Feature | Status |
|---|---|
| Configurable macro grammar | Implemented |
| Macro statement matching | Implemented |
| `#include` | Implemented |
| Relative include paths | Implemented |
| Recursive includes | Implemented |
| Circular include detection | Implemented |
| `#define` configuration | Partially implemented |
| `#define` substitution | Not implemented |
| `#undef` | Not implemented |
| Conditional compilation | Not implemented |

## Future Development

The next major feature is `#define` substitution.

Once implemented, macro expansion should happen before parsing so that declarations introduced by macros become visible to the parser and semantic analysis.

Semantic analysis will operate on the expanded program rather than needing to understand preprocessor directives itself.