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

    for (auto& [type, token] : data.at("type tokens").items()) {
        analyzer->type_translations[token] = type;
    }

    analyzer->permit_global_overshadowing = data.at("local variables can overshadow globals");
}
