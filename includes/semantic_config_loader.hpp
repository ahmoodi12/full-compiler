#pragma once

#include "json_validator.hpp"
#include "json.hpp"
#include "compiler_cxt.hpp"

class SemanticConfigLoader {
public:
    CompilerCxt& cxt;

    using T = JsonType;
    JsonValidator<ordered_json>::Schema json_schema{
        "", T::Object, {
            {"symbols", }
        }
    };

    SemanticConfigLoader(CompilerCxt& Cxt);
};
