#include "Support.hpp"

int main(int argc, char** argv) {
    const std::string suite = argc > 1 ? argv[1] : "all";
    const bool selected = suite == "evaluation" || suite == "search" || suite == "movegen";

    if (!selected || suite == "evaluation") runEvaluationRegressions();
    if (!selected || suite == "search") runSearchRegressions(selected ? argc - 1 : argc, selected ? argv + 1 : argv);
    if (!selected || suite == "movegen") runMoveGenerationRegressions();

    return failures ? 1 : 0;
}
