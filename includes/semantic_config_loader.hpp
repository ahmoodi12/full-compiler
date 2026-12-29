#pragma once

#include "json_validator.hpp"
#include "json.hpp"
#include "compiler_cxt.hpp"
#include "semantic_analyzer.hpp"

class SemanticConfigLoader {
public:
    CompilerCxt& cxt;

    using T = JsonType;
    JsonValidator<json>::Schema json_schema{
        "", T::Object, {
            {"type descriptions", T::Object, {
                    //expand later
                    {"(variable)", T::String},
                    {"(integer|float|void)", T::Object, {
                        {"token", T::String},
                        {"type name", T::String}
                    }},
                    {"(string|char)", T::Object, {
                        {"token", T::String},
                        {"type name", T::String},
                        {"quote chars", T::Object, {
                            {"start", T::String},
                            {"end", T::String}
                        }}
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
