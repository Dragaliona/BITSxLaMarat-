#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <unordered_map>
#include <algorithm>
#include <cmath>
#include <cctype>

struct RawEvent {
    double delta;
    std::string metric;
    double value;
};

struct Pacient {
    std::string id;
    int age = -1;
    std::string sex = "Unknown";
    std::string site_onset = "";
    bool has_onset = false;
    double onset_delta = 0.0;
    bool has_diag = false;
    double diag_delta = 0.0;
    int subgroup = 4; // Per defecte: Espinal Lent
    std::vector<RawEvent> events;
};