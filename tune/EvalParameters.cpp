#include "ParameterLayout.hpp"
#include "RuntimeEval.hpp"
#include "eval/hce/EvaluateConstants.hpp"
#include <iostream>
#include <stdexcept>
#include <algorithm>
using namespace Volatile;

#include <fstream>
#include <string>

parameters_t VolatileEval::get_initial_parameters() {
    parameters_t parameters;
    std::ifstream file(std::string(TUNE_DIR) + "/input_params.yml");
    if (!file) {
        throw std::runtime_error("Error: Could not open input_params.yml in " + std::string(TUNE_DIR));
    }

    const auto deployed = deployedParameters();
    size_t numParameters = deployed.size();

    std::string name;
    int32_t mg, eg;
    while (file >> name >> mg >> eg) {
        if (name.rfind("endgame_", 0) == 0 && parameters.size() < deployed.size())
            parameters.push_back(deployed[parameters.size()]);
        else parameters.push_back({ static_cast<tune_t>(mg), static_cast<tune_t>(eg) });
    }

    if (parameters.size() != numParameters) {
        throw std::runtime_error("Error: Expected" + std::to_string(numParameters) + "parameters in input_params.yml, got " + std::to_string(parameters.size()));
    }

    return parameters;
}

void VolatileEval::print_parameters(const parameters_t& parameters) {
    std::ifstream in_file(std::string(TUNE_DIR) + "/input_params.yml");
    std::ofstream out_file(std::string(TUNE_DIR) + "/output_params.yml");

    if (!in_file || !out_file) {
        std::cout << "Error: Could not open files for saving parameters." << std::endl;
        return;
    }

    std::string name;
    int32_t old_mg, old_eg;
    uint32_t idx = 0;

    while (in_file >> name >> old_mg >> old_eg) {
        if (idx >= parameters.size()) break;
        int tuned_mg = static_cast<int>(parameters[idx][0]);
        int tuned_eg = static_cast<int>(parameters[idx][1]);
        out_file << name << " " << tuned_mg << " " << tuned_eg << "\n";
        idx++;
    }

    std::cout << "✅ Tuned parameters saved to output_params.yml" << std::endl;
}

namespace {
    struct ParameterValues {
        parameters_t values;

        void packed(const int32_t& value) {
            values.push_back({(tune_t)(int16_t)(value & 0xffff),
                              (tune_t)(int16_t)((uint32_t)value >> 16)});
        }

        void reserved() { values.push_back({0, 0}); }

        void endgame(const int32_t& value) {
            values.push_back({0, (tune_t)(int16_t)((uint32_t)value >> 16)});
        }

        void material(int, int mg, int eg) {
            values.push_back({(tune_t)mg, (tune_t)eg});
        }
    };
}

parameters_t Volatile::deployedParameters() {
    ParameterValues parameters;
    visitParameterLayout(parameters);
    return parameters.values;
}
