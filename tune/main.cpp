#include "tuner.h"
#include <iostream>
#include <string>
#include <vector>
#include <filesystem>

#ifndef TUNE_DIR
#error "TUNE_DIR must be defined in CMake"
#endif

using namespace std;
using namespace Tuner;

int main(int argc, char** argv) {
    vector<DataSource> sources;
    string tune_dir = TUNE_DIR;

    cout << "Scanning " << tune_dir << " for tuning datasets (.epd)..." << endl;
    for (const auto& entry : std::filesystem::directory_iterator(tune_dir)) {
        if (entry.is_regular_file() && entry.path().extension() == ".epd") {
            DataSource source;
            source.path = entry.path().string();
            source.side_to_move_wdl = 0;
            source.position_limit = 0;
            sources.push_back(source);
            cout << "Found: " << source.path << endl;
        }
    }

    if(sources.empty()) {
        cout << "No .epd data sources found in " << tune_dir << endl;
        return -1;
    }

    run(sources);
    return 0;
}
