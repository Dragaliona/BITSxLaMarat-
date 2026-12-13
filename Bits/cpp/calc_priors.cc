//@author Paula Lage Capella
#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <unordered_map>
#include <algorithm>
#include <cmath>
#include <iomanip>

struct Point { double day, val; };

struct PatientSeries {
    int subgroup = 4;
    std::vector<Point> idx_resp, fvc, idx_eat, swal, weight_pct;
};

// Pendent Recta de regressió
double compute_ols_slope(const std::vector<Point>& pts) {
    int n = (int)pts.size();
    double sum_t = 0.0, sum_y = 0.0;
    for (const auto& p : pts) { sum_t += p.day; sum_y += p.val; }
    double mean_t = sum_t / n, mean_y = sum_y / n;

    double num = 0.0, den = 0.0;
    for (const auto& p : pts) {
        num += (p.day - mean_t) * (p.val - mean_y);
        den += (p.day - mean_t) * (p.day - mean_t);
    }
    return (den > 1e-6) ? (num / den) : 0.0;
}

//Mitjana mostral temps i mètrica pacient
std::pair<double, double> mean_and_std_trimmed(std::vector<double>& v) {
    if (v.empty()) return {-0.05, 0.05};
    std::sort(v.begin(), v.end());
    // Retallem el 2% més extrem per cada cua per eliminar soroll
    size_t trim = v.size() / 50;
    size_t start = trim;
    size_t end = (v.size() > 2 * trim) ? (v.size() - trim) : v.size();

    double sum = 0.0;
    size_t count = end - start;
    for (size_t i = start; i < end; ++i) sum += v[i];
    double mean = sum / count;

    double sq = 0.0;
    for (size_t i = start; i < end; ++i) sq += (v[i] - mean) * (v[i] - mean);
    double sd = (count > 1) ? std::sqrt(sq / (count - 1)) : 0.05;
    return {mean, sd};
}

int main() {
    std::ifstream in("patients_clean.csv");
    if (!in) {
        std::cerr << "Error: no s'ha trobat patients_clean.csv\n";
        return 1;
    }

    std::string line;
    std::getline(in, line); // Saltar capçalera

    std::unordered_map<std::string, PatientSeries> patients;
    while (std::getline(in, line)) {
        std::stringstream ss(line);
        std::string cell;
        std::vector<std::string> c;
        while (std::getline(ss, cell, ',')) c.push_back(cell);
        if (c.size() < 13) continue;

        std::string id = c[0];
        auto& p = patients[id];
        p.subgroup = std::stoi(c[1]);
        double day = std::stod(c[4]);

        double fvc   = std::stod(c[5]);
        double iresp = std::stod(c[7]);
        double swal  = std::stod(c[8]);
        double wpct  = std::stod(c[10]);
        double ieat  = std::stod(c[11]);

        if (fvc >= 0)   p.fvc.push_back({day, fvc});
        if (iresp >= 0) p.idx_resp.push_back({day, iresp});
        if (swal >= 0)  p.swal.push_back({day, swal});
        if (wpct >= 0)  p.weight_pct.push_back({day, wpct});
        if (ieat >= 0)  p.idx_eat.push_back({day, ieat});
    }

    // Subgrup (1..4) -> Mètrica -> llista de pendents
    std::unordered_map<int, std::unordered_map<std::string, std::vector<double>>> slopes;

    auto add_if_valid = [&](int g, const std::string& name, std::vector<Point>& pts) {
        if (pts.size() >= 3) {
            std::sort(pts.begin(), pts.end(), [](const Point& a, const Point& b) { return a.day < b.day; });
            if ((pts.back().day - pts.front().day) >= 14.0) { // Mínim 2 setmanes de seguiment
                slopes[g][name].push_back(compute_ols_slope(pts));
            }
        }
    };

    for (auto& kv : patients) {
        auto& p = kv.second;
        add_if_valid(p.subgroup, "INDEX_RESP", p.idx_resp);
        add_if_valid(p.subgroup, "FVC",        p.fvc);
        add_if_valid(p.subgroup, "INDEX_EAT",  p.idx_eat);
        add_if_valid(p.subgroup, "SWALLOWING", p.swal);
        add_if_valid(p.subgroup, "WEIGHT_PCT", p.weight_pct);
    }

    std::ofstream out("priors.txt");
    std::vector<std::string> metrics = {"INDEX_RESP", "FVC", "INDEX_EAT", "SWALLOWING", "WEIGHT_PCT"};

    std::cout << std::fixed << std::setprecision(5);
    out << std::fixed << std::setprecision(6);

    for (int g = 1; g <= 4; ++g) {
        for (const auto& m : metrics) {
            auto& vec = slopes[g][m];
            auto [mean_s, std_s] = mean_and_std_trimmed(vec);
            out << g << " " << m << " " << mean_s << " " << std_s << " " << vec.size() << "\n";
            std::cout << "Grup " << g << " | " << std::setw(10) << m
                      << " | beta=" << std::setw(9) << mean_s
                      << " (sd=" << std_s << ", n=" << vec.size() << ")\n";
        }
    }

    std::cout << "\nFitxer priors.txt generat correctament!\n";

}