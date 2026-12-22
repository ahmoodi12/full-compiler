#pragma once

#include "json_validator.hpp"
#include "json.hpp"
#include "compiler_cxt.hpp"

class SemanticConfigLoader {
public:
    CompilerCxt& cxt;

    using T = JsonType;
    JsonValidator<json>::Schema json_schema{
        "", T::Object, {
            {"type tokens", T::Object, {
                    //expand later
                    {"(variable)", T::String},
                    {"(integer|float|string)", T::Object, {
                        {"token", T::String},
                        {"type name", T::String}
                    }}
                }
            },
            {"local variables can overshadow globals", T::Bool}
        }
    };

    JsonValidator<json> json_validator;

    SemanticConfigLoader(CompilerCxt& Cxt);

    void load(SemanticAnalyzer *analyzer, std::filesystem::path file);

};
