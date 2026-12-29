#include "semantic_config_loader.hpp"
#include "utils.hpp"
#include "json_validator.hpp"
#include "semantic_analyzer.hpp"

#include <unordered_map>
#include <filesystem>

SemanticConfigLoader::SemanticConfigLoader(CompilerCxt& Cxt) 
: cxt(Cxt), json_validator(cxt, json_schema) {}

void SemanticConfigLoader::load(
    SemanticAnalyzer* analyzer,
    std::filesystem::path file) {

    json data = load_and_validate_json(cxt, file, json_validator);
    
    for (auto& [type, values] : data.at("type descriptions").items()) {
        if (type == "variable") {
            analyzer->type_descriptions[values] = {.token_label = values};
            analyzer->type_descriptions[values].compiler_type = "variable";
        }
        else {
            SemanticAnalyzer::Type type_obj{type, values.at("token"), values.at("type name")};
            if (values.contains("quote chars")){
                type_obj.quotes.first = values.at("quote chars").at("start");
                type_obj.quotes.second = values.at("quote chars").at("end");
            }
            analyzer->type_descriptions[values.at("token")] = type_obj;
        }
    }

    analyzer->symbols_table.permit_global_overshadowing = data.at("local variables can overshadow globals");
}
