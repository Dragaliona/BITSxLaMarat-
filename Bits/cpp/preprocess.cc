//@author Paula Lage Capella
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

struct Patient {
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

// Neteja BOM UTF-8 d'Excel, espais, salts \r i cometes
std::string trim(const std::string& s) {
    size_t start = 0;
    if (s.size() >= 3 &&
        (unsigned char)s[0] == 0xEF &&
        (unsigned char)s[1] == 0xBB &&
        (unsigned char)s[2] == 0xBF) {
        start = 3;
    }
    while (start < s.size() && (std::isspace((unsigned char)s[start]) || s[start] == '"')) start++;
    size_t end = s.size();
    while (end > start && (std::isspace((unsigned char)s[end - 1]) || s[end - 1] == '"')) end--;
    return s.substr(start, end - start);
}

bool to_double(const std::string& s, double& out) {
    std::string t = trim(s);
    if (t.empty() || t == "-" || t == "NA" || t == "na" || t == "Normal") return false;
    std::replace(t.begin(), t.end(), ',', '.'); // Per si Excel ha posat comes decimals
    try {
        size_t idx = 0;
        out = std::stod(t, &idx);
        return idx > 0 && std::isfinite(out);
    } catch (...) {
        return false;
    }
}
// Normalitza noms de columna ("Site of onset" -> "site_of_onset")
std::string norm_col(const std::string& s) {
    std::string t = trim(s);
    std::string out;
    for (char c : t) {
        if (c == ' ' || c == '-' || c == '/' || c == '(' || c == ')') {
            if (!out.empty() && out.back() != '_') out.push_back('_');
        } else {
            out.push_back((char)std::tolower((unsigned char)c));
        }
    }
    while (!out.empty() && out.back() == '_') out.pop_back();
    return out;
}

// Separa una línia CSV respectant comes dins de cometes "..."
std::vector<std::string> split_csv(const std::string& line, char sep = ',') {
    std::vector<std::string> cols;
    std::string cur;
    bool in_quotes = false;
    for (char c : line) {
        if (c == '"') {
            in_quotes = !in_quotes;
        } else if (c == sep && !in_quotes) {
            cols.push_back(trim(cur));
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    cols.push_back(trim(cur));
    return cols;
}

char detect_separator(const std::string& header_line) {
    int commas = std::count(header_line.begin(), header_line.end(), ',');
    int semis  = std::count(header_line.begin(), header_line.end(), ';');
    return (semis > commas) ? ';' : ',';
}

std::unordered_map<std::string, int> map_headers(const std::vector<std::string>& cols) {
    std::unordered_map<std::string, int> idx;
    for (int i = 0; i < (int)cols.size(); ++i) {
        idx[norm_col(cols[i])] = i;
    }
    return idx;
}

int find_col(const std::unordered_map<std::string, int>& h, const std::vector<std::string>& candidates) {
    for (const auto& c : candidates) {
        auto it = h.find(c);
        if (it != h.end()) return it->second;
    }
    for (const auto& c : candidates) {
        for (const auto& kv : h) {
            if (kv.first.find(c) != std::string::npos) return kv.second;
        }
    }
    return -1;
}

int main(int argc, char* argv[]) {
    // Carpeta per defecte "./data/"
    std::string dir = (argc > 1) ? std::string(argv[1]) : "./data/";
    if (!dir.empty() && dir.back() != '/' && dir.back() != '\\') dir += "/";

    // Noms dels 5 fitxers CSV
    std::string f_demo  = dir + "F_PROACT_DEMOGRAPHICS.csv";
    std::string f_hist  = dir + "F_PROACT_ALSHISTORY.csv";
    std::string f_als   = dir + "F_PROACT_ALSFRS.csv";
    std::string f_fvc   = dir + "F_PROACT_FVC.csv";
    std::string f_vital = dir + "F_PROACT_VITALSIGNS.csv";

    std::unordered_map<std::string, Patient> db;

    // 1. DEMOGRAPHICS
    {
        std::ifstream in(f_demo);
        std::string line;
        if (in && std::getline(in, line)) {
            char sep = detect_separator(line);
            auto h = map_headers(split_csv(line, sep));
            int c_id  = find_col(h, {"subjectid", "subject_id"});
            int c_age = find_col(h, {"age"});
            int c_sex = find_col(h, {"sex", "gender"});

            while (std::getline(in, line)) {
                auto cols = split_csv(line, sep);
                if (c_id < 0 || c_id >= (int)cols.size() || cols[c_id].empty()) continue;
                auto& p = db[cols[c_id]];
                p.id = cols[c_id];
                double val;
                if (c_age >= 0 && c_age < (int)cols.size() && to_double(cols[c_age], val)) p.age = (int)val;
                if (c_sex >= 0 && c_sex < (int)cols.size() && !cols[c_sex].empty()) p.sex = cols[c_sex];
            }
        } else {
            std::cerr << "[AVIS] No s'ha pogut obrir: " << f_demo << "\n";
        }
    }

    // 2. SUBJECT ALS HISTORY
    {
        std::ifstream in(f_hist);
        std::string line;
        if (in && std::getline(in, line)) {
            char sep = detect_separator(line);
            auto h = map_headers(split_csv(line, sep));
            int c_id    = find_col(h, {"subjectid", "subject_id"});
            int c_site  = find_col(h, {"site_of_onset", "onset_site"});
            int c_onset = find_col(h, {"onset_delta"});
            int c_diag  = find_col(h, {"diagnosis_delta"});
            while (std::getline(in, line)) {
                auto cols = split_csv(line, sep);
                if (c_id < 0 || c_id >= (int)cols.size() || cols[c_id].empty()) continue;
                auto& p = db[cols[c_id]];
                p.id = cols[c_id];
                if (c_site >= 0 && c_site < (int)cols.size() && !cols[c_site].empty()) p.site_onset = cols[c_site];
                double v;
                if (c_onset >= 0 && c_onset < (int)cols.size() && to_double(cols[c_onset], v)) { p.onset_delta = v; p.has_onset = true; }
                if (c_diag >= 0 && c_diag < (int)cols.size() && to_double(cols[c_diag], v)) { p.diag_delta = v; p.has_diag = true; }
            }
        } else {
            std::cerr << "[AVIS] No s'ha pogut obrir: " << f_hist << "\n";
        }
    }

    // 3. ALSFRS(R)
    {
        std::ifstream in(f_als);
        std::string line;
        if (in && std::getline(in, line)) {
            char sep = detect_separator(line);
            auto h = map_headers(split_csv(line, sep));
            int c_id     = find_col(h, {"subjectid", "subject_id"});
            int c_delta  = find_col(h, {"alsfrs_delta", "delta"});
            int c_swal   = find_col(h, {"swallowing"});
            int c_saliv  = find_col(h, {"salivation"});
            int c_speech = find_col(h, {"speech"});
            int c_gastro = find_col(h, {"with_gastrostomy"});
            int c_dysp   = find_col(h, {"dyspnea"});
            int c_ortho  = find_col(h, {"orthopnea"});
            int c_rins   = find_col(h, {"respiratory_insufficiency"});
            int c_resp   = find_col(h, {"respiratory"});
            // Al bloc ALSFRS:
            std::cout << "[DEBUG ALSFRS] c_id=" << c_id << " c_delta=" << c_delta << " c_swal=" << c_swal << "\n";

            while (std::getline(in, line)) {
                auto cols = split_csv(line, sep);
                double delta, v;
                if (c_id < 0 || c_delta < 0 || c_id >= (int)cols.size() || c_delta >= (int)cols.size()) continue;
                if (cols[c_id].empty() || !to_double(cols[c_delta], delta)) continue;
                auto& p = db[cols[c_id]];
                p.id = cols[c_id];

                if (c_swal >= 0 && c_swal < (int)cols.size() && to_double(cols[c_swal], v) && v >= 0 && v <= 4)
                    p.events.push_back({delta, "swallowing", v});
                if (c_saliv >= 0 && c_saliv < (int)cols.size() && to_double(cols[c_saliv], v) && v >= 0 && v <= 4)
                    p.events.push_back({delta, "salivation", v});
                if (c_speech >= 0 && c_speech < (int)cols.size() && to_double(cols[c_speech], v) && v >= 0 && v <= 4)
                    p.events.push_back({delta, "speech", v});
                if (c_gastro >= 0 && c_gastro < (int)cols.size() && to_double(cols[c_gastro], v))
                    p.events.push_back({delta, "gastro", 1.0});

                // Unificació respiratòria (ALSFRS-R vs ALSFRS antic)
                double r_sum = 0.0; int r_cnt = 0;
                if (c_dysp >= 0 && c_dysp < (int)cols.size() && to_double(cols[c_dysp], v)) { r_sum += v; r_cnt++; }
                if (c_ortho >= 0 && c_ortho < (int)cols.size() && to_double(cols[c_ortho], v)) { r_sum += v; r_cnt++; }
                if (c_rins >= 0 && c_rins < (int)cols.size() && to_double(cols[c_rins], v)) { r_sum += v; r_cnt++; }

                if (r_cnt > 0) {
                    p.events.push_back({delta, "resp_alsfrs", r_sum / r_cnt});
                } else if (c_resp >= 0 && c_resp < (int)cols.size() && to_double(cols[c_resp], v) && v >= 0 && v <= 4) {
                    p.events.push_back({delta, "resp_alsfrs", v});
                }
            }
        } else {
            std::cerr << "[ERROR] No s'ha pogut obrir: " << f_als << "\n";
        }
    }

    // 4. FORCED VITAL CAPACITY (FVC)
    {
        std::ifstream in(f_fvc);
        std::string line;
        if (in && std::getline(in, line)) {
            char sep = detect_separator(line);
            auto h = map_headers(split_csv(line, sep));
            int c_id    = find_col(h, {"subjectid", "subject_id"});
            int c_delta = find_col(h, {"forced_vital_capacity_delta", "fvc_delta", "delta"});
            int c_lit   = find_col(h, {"subject_liters"});
            int c_norm  = find_col(h, {"subject_normal"});
            // Al bloc FVC:
            std::cout << "[DEBUG FVC] c_id=" << c_id << " c_delta=" << c_delta << " c_lit=" << c_lit << " c_norm=" << c_norm << "\n";
            while (std::getline(in, line)) {
                auto cols = split_csv(line, sep);
                double delta, lit, norm;
                if (c_id < 0 || c_delta < 0 || c_lit < 0 || c_norm < 0) break;
                if (c_norm >= (int)cols.size() || cols[c_id].empty()) continue;
                if (to_double(cols[c_delta], delta) && to_double(cols[c_lit], lit) && to_double(cols[c_norm], norm) && norm > 0.1) {
                    double fvc_pct = (lit / norm) * 100.0;
                    if (fvc_pct >= 5.0 && fvc_pct <= 160.0) { // Filtre fisiològic
                        auto& p = db[cols[c_id]];
                        p.id = cols[c_id];
                        p.events.push_back({delta, "fvc_pct", fvc_pct});
                    }
                }
            }
        } else {
            std::cerr << "[AVIS] No s'ha pogut obrir: " << f_fvc << "\n";
        }
    }

    // 5. VITAL SIGNS (PES)
    {
        std::ifstream in(f_vital);
        std::string line;
        if (in && std::getline(in, line)) {
            char sep = detect_separator(line);
            auto h = map_headers(split_csv(line, sep));
            int c_id    = find_col(h, {"subjectid", "subject_id"});
            int c_delta = find_col(h, {"vital_signs_delta", "delta"});
            int c_w     = find_col(h, {"weight"});
            int c_unit  = find_col(h, {"weight_units", "weight_unit"});
            // Al bloc VITAL SIGNS:
            std::cout << "[DEBUG VITAL] c_id=" << c_id << " c_delta=" << c_delta << " c_w=" << c_w << "\n";
            while (std::getline(in, line)) {
                auto cols = split_csv(line, sep);
                double delta, w;
                if (c_id < 0 || c_delta < 0 || c_w < 0 || c_w >= (int)cols.size()) continue;
                if (cols[c_id].empty() || !to_double(cols[c_delta], delta) || !to_double(cols[c_w], w)) continue;

                std::string unit = (c_unit >= 0 && c_unit < (int)cols.size()) ? norm_col(cols[c_unit]) : "kg";
                if (unit == "lbs" || unit == "pounds" || unit == "lb") w *= 0.453592;
                else if (unit == "g" || unit == "grams") w /= 1000.0;

                if (w >= 25.0 && w <= 200.0) { // Filtre fisiològic en kg
                    auto& p = db[cols[c_id]];
                    p.id = cols[c_id];
                    p.events.push_back({delta, "weight_kg", w});
                }
            }
        } else {
            std::cerr << "[AVIS] No s'ha pogut obrir: " << f_vital << "\n";
        }
    }

    // EXPORTACIÓ DEL FITXER NET ÚNIC
    std::ofstream out("patients_clean.csv");
    out << "SubjectID,Subgroup,Age,Sex,Day,FVC_pct,Resp_ALSFRS,Index_Resp,Swallowing,Weight_kg,Weight_pct,Index_Eat,Has_Gastrostomy\n";

    int valid_patients = 0, total_visits = 0;

    for (auto& kv : db) {
        Patient& p = kv.second;
        if (p.events.empty()) continue;

        // Assignació del subgrup g (1..4)
        std::string s_low = norm_col(p.site_onset);
        bool is_bulbar = (s_low.find("bulbar") != std::string::npos);
        bool is_fast = (p.has_onset && p.has_diag && std::abs(p.diag_delta - p.onset_delta) < 365.0);
        if (is_bulbar) p.subgroup = is_fast ? 1 : 2;
        else           p.subgroup = is_fast ? 3 : 4;

        // Ordenar cronològicament
        std::sort(p.events.begin(), p.events.end(), [](const RawEvent& a, const RawEvent& b) {
            return a.delta < b.delta;
        });

        // Agrupar en visites (finestra de +-7 dies)
        struct Visit {
            double day;
            std::unordered_map<std::string, std::pair<double, int>> acc;
        };
        std::vector<Visit> visits;
        for (const auto& ev : p.events) {
            if (visits.empty() || (ev.delta - visits.back().day) > 7.0) {
                visits.push_back({ev.delta, {}});
            }
            visits.back().acc[ev.metric].first += ev.value;
            visits.back().acc[ev.metric].second += 1;
        }

        // Trobar pes basal P(t0)
        double base_weight = -1.0;
        for (const auto& v : visits) {
            auto it = v.acc.find("weight_kg");
            if (it != v.acc.end()) {
                base_weight = it->second.first / it->second.second;
                break;
            }
        }

        bool patient_has_rows = false;
        for (const auto& v : visits) {
            auto get_val = [&](const std::string& m) -> double {
                auto it = v.acc.find(m);
                return (it != v.acc.end()) ? (it->second.first / it->second.second) : -1.0;
            };

            double fvc    = get_val("fvc_pct");
            double r_als  = get_val("resp_alsfrs");
            double swal   = get_val("swallowing");
            double saliv  = get_val("salivation");
            double speech = get_val("speech");
            double w_kg   = get_val("weight_kg");
            int gastro    = (get_val("gastro") > 0) ? 1 : 0;

            double w_pct = (w_kg > 0 && base_weight > 0) ? (w_kg / base_weight) * 100.0 : -1.0;

            // Índex Respirar (0..100)
            double num_r = 0.0, den_r = 0.0;
            if (fvc >= 0)   { num_r += 0.60 * std::min(100.0, fvc); den_r += 0.60; }
            if (r_als >= 0) { num_r += 0.40 * ((r_als / 4.0) * 100.0); den_r += 0.40; }
            double idx_resp = (den_r > 0) ? (num_r / den_r) : -1.0;

            // Índex Menjar (0..100)
            double num_e = 0.0, den_e = 0.0;
            if (swal >= 0)   { num_e += 0.45 * ((swal / 4.0) * 100.0); den_e += 0.45; }
            if (w_kg > 0 && base_weight > 0) {
                double s_w = 100.0 - ((base_weight - w_kg) / (base_weight * 0.15)) * 100.0;
                s_w = std::min(100.0, std::max(0.0, s_w));
                num_e += 0.35 * s_w;
                den_e += 0.35;
            }
            if (speech >= 0) { num_e += 0.10 * ((speech / 4.0) * 100.0); den_e += 0.10; }
            if (saliv >= 0)  { num_e += 0.10 * ((saliv / 4.0) * 100.0); den_e += 0.10; }
            double idx_eat = (den_e > 0) ? (num_e / den_e) : -1.0;

            if (idx_resp < 0 && idx_eat < 0) continue;

            out << p.id << "," << p.subgroup << "," << p.age << "," << p.sex << ","
                << (int)std::round(v.day) << "," << fvc << "," << r_als << "," << idx_resp << ","
                << swal << "," << w_kg << "," << w_pct << "," << idx_eat << "," << gastro << "\n";
            total_visits++;
            patient_has_rows = true;
        }
        if (patient_has_rows) valid_patients++;
    }

    std::cout << "Fet! Pacients valids processats: " << valid_patients
              << " | Visites totals exportades: " << total_visits << "\n";
}