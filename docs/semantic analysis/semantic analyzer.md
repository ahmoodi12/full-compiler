# Semantic Analysis

## Overview

Semantic analysis is the compiler stage responsible for checking whether a program follows the language's rules and has a valid meaning.

While the parser checks syntax, semantic analysis checks declarations, types, scopes, function calls, and other language rules.

The planned compiler pipeline is:

```text
Lexer → Parser → AST → Semantic Analysis → IR → Optimization → Code Generation
```

## Responsibilities

The semantic analyzer will perform the following checks:

- **Declaration checking:** Ensure variables and functions are declared before use.
- **Type checking:** Verify that expressions and assignments use compatible types.
- **Scope checking:** Ensure identifiers are only accessible within their valid scope.
- **Function checking:** Validate function calls, argument counts, argument types, and return types.
- **Duplicate checking:** Detect duplicate declarations within the same scope.
- **Control-flow checking:** Validate conditions and return statements.

## Symbol Table and Scopes

A symbol table will keep track of declared variables and functions.

Each symbol should contain:

- Name
- Symbol kind (variable or function)
- Data type
- Scope
- Declaration location

Nested scopes will allow variables to be declared inside functions and blocks. When an identifier is used, the analyzer will search the current scope and then its parent scopes.

## Type System

The initial type system is planned to support:

| Type | Description |
|---|---|
| `int` | Integer values |
| `float` | Floating-point values |
| `char` | Character values |
| `string` | Text values |
| `bool` | Boolean values |
| `void` | No return value |

The analyzer should verify that operations use compatible types. For example, arithmetic operations should use numeric values, and function return values should match their declared return types.

## Implementation

Semantic analysis will be implemented as a separate stage that receives the AST from the parser.

A possible file structure:

```text
semantic/
├── semantic_analyzer.hpp
├── semantic_analyzer.cpp
├── symbol_table.hpp
├── symbol_table.cpp
└── type.hpp
```

Implementation steps:

1. Create the type representation.
2. Implement symbol tables and nested scopes.
3. Traverse the AST and collect declarations.
4. Resolve identifiers and function references.
5. Implement expression and assignment type checking.
6. Validate function calls and return statements.
7. Add semantic error reporting.
8. Connect semantic analysis to the compiler pipeline.

A two-pass approach is recommended:

- **Pass 1:** Collect declarations, including variables and functions.
- **Pass 2:** Check expressions and statements using the collected symbols.

## Error Reporting

Semantic errors should include a clear message and the source location where the problem occurred.

Examples include:

- Undeclared variable.
- Duplicate declaration.
- Incompatible types.
- Incorrect number of function arguments.
- Invalid return type.
- Identifier used outside its scope.

## Testing

The semantic analyzer should be tested using ASTs produced by the parser.

Tests should cover both valid programs and programs containing semantic errors, including:

- Using undeclared variables.
- Declaring variables more than once.
- Assigning incompatible types.
- Calling functions with incorrect arguments.
- Returning incorrect types.
- Accessing variables outside their scope.

## Expected Result

The goal is to ensure that programs are not only syntactically valid but also follow the language's declaration, type, function, and scope rules.

Only programs that pass semantic analysis should proceed to intermediate representation (IR) generation.

> **Status:** Planned — semantic analysis has not yet been implemented.