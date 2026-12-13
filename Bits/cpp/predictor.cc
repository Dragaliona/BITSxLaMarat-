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
struct Prior { double mean_slope = -0.05, std_slope = 0.05; };

struct PredResult {
    double current_val = -1.0;
    double last_day = 0.0;
    double slope_day = 0.0;
    double slope_opt = 0.0;
    double slope_pess = 0.0;
    double days_warn = -1.0;
    double days_crit = -1.0;
    std::string risk = "GREEN";
};

PredResult run_wls_shrinkage(const std::vector<Point>& pts, const Prior& prior,
                             double warn_thresh, double crit_thresh,
                             double lambda = 0.000693, double k = 2.00, double z = 6.00) {
    PredResult res;
    if (pts.empty()) { res.risk = "UNKNOWN"; return res; }

    int n = (int)pts.size();
    res.last_day = pts.back().day;
    res.current_val = pts.back().val;

    double beta_pac = prior.mean_slope;
    if (n >= 2) {
        double sum_w = 0.0, sum_wt = 0.0, sum_wy = 0.0;
        for (const auto& p : pts) {
            double w = std::exp(-lambda * (res.last_day - p.day));
            sum_w += w; sum_wt += w * p.day; sum_wy += w * p.val;
        }
        double mt = sum_wt / sum_w, my = sum_wy / sum_w;
        double num = 0.0, den = 0.0;
        for (const auto& p : pts) {
            double w = std::exp(-lambda * (res.last_day - p.day));
            num += w * (p.day - mt) * (p.val - my);
            den += w * (p.day - mt) * (p.day - mt);
        }
        if (den > 1e-6) beta_pac = num / den;
    }

    double alpha = (double)std::max(0, n - 1) / (std::max(0, n - 1) + k);
    double beta_comb = alpha * beta_pac + (1.0 - alpha) * prior.mean_slope;
    res.slope_day = std::min(0.0, beta_comb);

    double unc = prior.std_slope * (1.0 - 0.5 * alpha);
    res.slope_opt  = std::min(0.0, res.slope_day + z * unc);
    res.slope_pess = res.slope_day - z * unc;

    auto calc_days = [&](double T) -> double {
        if (res.current_val <= T) return 0.0;
        if (res.slope_day >= -1e-6) return -1.0; // Estable
        return (T - res.current_val) / res.slope_day;
    };

    res.days_warn = calc_days(warn_thresh);
    res.days_crit = calc_days(crit_thresh);

    if (res.current_val <= crit_thresh || (res.days_crit >= 0 && res.days_crit <= 90.0)) {
        res.risk = "RED";
    } else if (res.current_val <= warn_thresh || (res.days_warn >= 0 && res.days_warn <= 90.0)) {
        res.risk = "YELLOW";
    } else {
        res.risk = "GREEN";
    }
    return res;
}

std::string format_series(const std::vector<Point>& pts) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1);
    for (size_t i = 0; i < pts.size(); ++i) {
        if (i > 0) oss << ";";
        oss << (int)pts[i].day << ":" << pts[i].val;
    }
    return oss.str();
}

std::string format_projection(const PredResult& r) {
    if (r.current_val < 0) return "";
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1);
    std::vector<int> horizons = {0, 30, 60, 90, 180, 270};
    for (size_t i = 0; i < horizons.size(); ++i) {
        if (i > 0) oss << ";";
        int dt = horizons[i];
        double y_mid  = std::max(0.0, std::min(100.0, r.current_val + r.slope_day * dt));
        double y_opt  = std::max(0.0, std::min(100.0, r.current_val + r.slope_opt * dt));
        double y_pess = std::max(0.0, std::min(100.0, r.current_val + r.slope_pess * dt));
        oss << (int)(r.last_day + dt) << ":" << y_mid << ":" << y_opt << ":" << y_pess;
    }
    return oss.str();
}

int main(int argc, char* argv[]) {
    if (argc < 4) {
        std::cout << "STATUS=ERROR\n";
        std::cout << "MESSAGE=Arguments insuficients. Us: ./predictor <priors_path> <csv_path> <SubjectID> [visita...]\n";
        return 0;
    }

    std::string priors_path = argv[1];
    std::string csv_path    = argv[2];
    std::string target_id   = argv[3];

    // 1. Carregar priors des del path passat per argument
    std::unordered_map<int, std::unordered_map<std::string, Prior>> priors;
    {
        std::ifstream pin(priors_path);
        if (!pin) {
            std::cout << "STATUS=ERROR\n";
            std::cout << "MESSAGE=No s'ha trobat el fitxer de priors a: " << priors_path << "\n";
            return 0;
        }
        int g; std::string m; double mean_s, std_s; int cnt;
        while (pin >> g >> m >> mean_s >> std_s >> cnt) {
            priors[g][m] = {mean_s, std_s};
        }
    }

    // 2. Cercar el pacient al CSV passat per argument
    bool patient_exists = false;
    int subgroup = 4, age = -1, has_gastro = 0;
    std::string sex = "Unknown";
    double base_weight = -1.0;
    std::vector<Point> s_iresp, s_fvc, s_ieat, s_swal, s_wpct;

    {
        std::ifstream in(csv_path);
        if (!in) {
            std::cout << "STATUS=ERROR\n";
            std::cout << "MESSAGE=No s'ha trobat la base de dades CSV a: " << csv_path << "\n";
            return 0;
        }
        std::string line;
        std::getline(in, line); // Capçalera
        while (std::getline(in, line)) {
            std::stringstream ss(line);
            std::string cell;
            std::vector<std::string> c;
            while (std::getline(ss, cell, ',')) c.push_back(cell);
            if (c.size() < 13 || c[0] != target_id) continue;

            patient_exists = true;
            subgroup = std::stoi(c[1]);
            age = std::stoi(c[2]);
            sex = c[3];
            double day   = std::stod(c[4]);
            double fvc   = std::stod(c[5]);
            double iresp = std::stod(c[7]);
            double swal  = std::stod(c[8]);
            double wkg   = std::stod(c[9]);
            double wpct  = std::stod(c[10]);
            double ieat  = std::stod(c[11]);
            if (std::stoi(c[12]) == 1) has_gastro = 1;

            if (base_weight < 0 && wkg > 0) base_weight = wkg;
            if (fvc >= 0)   s_fvc.push_back({day, fvc});
            if (iresp >= 0) s_iresp.push_back({day, iresp});
            if (swal >= 0)  s_swal.push_back({day, swal});
            if (wpct >= 0)  s_wpct.push_back({day, wpct});
            if (ieat >= 0)  s_ieat.push_back({day, ieat});
        }
    }

    // Validació d'existència abans de fer cap càlcul o escriptura
    bool is_creation_call = (argc >= 13); // Porta Subgroup, Age i Sex als args 10, 11, 12

    if (!patient_exists && !is_creation_call) {
        std::cout << "STATUS=NOT_FOUND\n";
        std::cout << "SUBJECT_ID=" << target_id << "\n";
        std::cout << "MESSAGE=El pacient '" << target_id << "' no existeix a la base de dades. Crea'l abans d'afegir-hi visites.\n";
        return 0;
    }

    if (patient_exists && is_creation_call) {
        std::cout << "STATUS=ALREADY_EXISTS\n";
        std::cout << "SUBJECT_ID=" << target_id << "\n";
        std::cout << "MESSAGE=El pacient '" << target_id << "' ja existeix. Selecciona'l per afegir una nova visita.\n";
        return 0;
    }

    // 3. Nova visita (Simulació, Guardat en pacient existent o Alta de pacient nou)
    if (argc >= 9) {
        double sim_day  = std::stod(argv[4]);
        double sim_fvc  = std::stod(argv[5]);
        double sim_rals = std::stod(argv[6]);
        double sim_swal = std::stod(argv[7]);
        double sim_wkg  = std::stod(argv[8]);
        bool save_to_db = (argc >= 10 && std::stoi(argv[9]) == 1);

        if (is_creation_call) {
            subgroup = std::stoi(argv[10]);
            age      = std::stoi(argv[11]);
            sex      = argv[12];
            if (subgroup < 1 || subgroup > 4) {
                std::cout << "STATUS=ERROR\n";
                std::cout << "MESSAGE=El subgrup clinic ha de ser un valor entre 1 i 4.\n";
                return 0;
            }
        }

        double new_iresp = -1.0;
        double num_r = 0.0, den_r = 0.0;
        if (sim_fvc >= 0)  { num_r += 0.60 * std::min(100.0, sim_fvc); den_r += 0.60; }
        if (sim_rals >= 0) { num_r += 0.40 * ((sim_rals / 4.0) * 100.0); den_r += 0.40; }
        if (den_r > 0) new_iresp = num_r / den_r;

        double new_wpct = -1.0;
        if (sim_wkg > 0) {
            if (base_weight < 0) base_weight = sim_wkg;
            new_wpct = (sim_wkg / base_weight) * 100.0;
        }

        double new_ieat = -1.0;
        double num_e = 0.0, den_e = 0.0;
        if (sim_swal >= 0) { num_e += 0.45 * ((sim_swal / 4.0) * 100.0); den_e += 0.45; }
        if (sim_wkg > 0 && base_weight > 0) {
            double sw = std::min(100.0, std::max(0.0, 100.0 - ((base_weight - sim_wkg) / (base_weight * 0.15)) * 100.0));
            num_e += 0.35 * sw; den_e += 0.35;
        }
        if (den_e > 0) new_ieat = num_e / den_e;

        if (sim_fvc >= 0)   s_fvc.push_back({sim_day, sim_fvc});
        if (new_iresp >= 0) s_iresp.push_back({sim_day, new_iresp});
        if (sim_swal >= 0)  s_swal.push_back({sim_day, sim_swal});
        if (new_wpct >= 0)  s_wpct.push_back({sim_day, new_wpct});
        if (new_ieat >= 0)  s_ieat.push_back({sim_day, new_ieat});

        auto by_day = [](const Point& a, const Point& b) { return a.day < b.day; };
        std::sort(s_fvc.begin(), s_fvc.end(), by_day);
        std::sort(s_iresp.begin(), s_iresp.end(), by_day);
        std::sort(s_swal.begin(), s_swal.end(), by_day);
        std::sort(s_wpct.begin(), s_wpct.end(), by_day);
        std::sort(s_ieat.begin(), s_ieat.end(), by_day);

        if (save_to_db && (is_creation_call || new_iresp >= 0 || new_ieat >= 0)) {
            std::ofstream db_out(csv_path, std::ios::app);
            if (db_out) {
                db_out << target_id << "," << subgroup << "," << age << "," << sex << ","
                       << (int)std::round(sim_day) << "," << sim_fvc << "," << sim_rals << "," << new_iresp << ","
                       << sim_swal << "," << sim_wkg << "," << new_wpct << "," << new_ieat << "," << has_gastro << "\n";
            }
        }
    }

    // 4. Executar prediccions
    auto r_idx  = run_wls_shrinkage(s_iresp, priors[subgroup]["INDEX_RESP"], 75.0, 50.0);
    auto r_fvc  = run_wls_shrinkage(s_fvc,   priors[subgroup]["FVC"],        80.0, 50.0);
    auto e_idx  = run_wls_shrinkage(s_ieat,  priors[subgroup]["INDEX_EAT"],  75.0, 45.0);
    auto e_swal = run_wls_shrinkage(s_swal,  priors[subgroup]["SWALLOWING"], 2.5,  1.5);
    auto e_wpct = run_wls_shrinkage(s_wpct,  priors[subgroup]["WEIGHT_PCT"], 95.0, 90.0);

    auto worst_risk = [](const std::string& a, const std::string& b) {
        if (a == "RED" || b == "RED") return std::string("RED");
        if (a == "YELLOW" || b == "YELLOW") return std::string("YELLOW");
        return (a == "UNKNOWN") ? b : a;
    };

    std::string final_resp_risk = worst_risk(r_idx.risk, r_fvc.risk);
    std::string final_eat_risk  = worst_risk(e_idx.risk, worst_risk(e_swal.risk, e_wpct.risk));

    std::string exp_msg = "Evolucio dins dels parametres estables.";
    if (final_resp_risk == "RED" || final_eat_risk == "RED") {
        exp_msg = "ALERTA CRITICA: ";
        if (r_fvc.risk == "RED") exp_msg += "FVC% prop o per sota del 50% (valorar ventilacio). ";
        else if (r_idx.risk == "RED") exp_msg += "Deteriorament respiratori accelerat (<90 dies al llindar). ";
        if (e_swal.risk == "RED") exp_msg += "Disfagia severa (Swallowing <= 1.5, alt risc d'aspiracio). ";
        else if (e_wpct.risk == "RED") exp_msg += "Perdua de pes critica (>= 10% respecte basal). ";
        else if (e_idx.risk == "RED") exp_msg += "Deteriorament nutricional accelerat (<90 dies al llindar critic). ";
    } else if (final_resp_risk == "YELLOW" || final_eat_risk == "YELLOW") {
        exp_msg = "AVIS PREVENTIU: ";
        if (final_resp_risk == "YELLOW") exp_msg += "Tendencia de caiguda respiratoria detectada (<90 dies a FVC 80%). ";
        if (final_eat_risk == "YELLOW")  exp_msg += "Inici de compromis nutricional o de deglucio (finestra gastrostomia). ";
    }

    // 5. Sortida CLAU=VALOR per a Java
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "STATUS=OK\n";
    std::cout << "SUBJECT_ID=" << target_id << "\n";
    std::cout << "SUBGROUP=" << subgroup << "\n";
    std::cout << "AGE=" << age << "\n";
    std::cout << "SEX=" << sex << "\n";
    std::cout << "HAS_GASTROSTOMY=" << has_gastro << "\n";

    std::cout << "RESP_RISK=" << final_resp_risk << "\n";
    std::cout << "RESP_CURRENT=" << r_idx.current_val << "\n";
    std::cout << "RESP_SLOPE_MONTH=" << r_idx.slope_day * 30.0 << "\n";
    std::cout << "RESP_DAYS_CRIT=" << r_idx.days_crit << "\n";
    std::cout << "FVC_CURRENT=" << r_fvc.current_val << "\n";
    std::cout << "FVC_DAYS_CRIT=" << r_fvc.days_crit << "\n";
    std::cout << "RESP_HISTORY=" << format_series(s_iresp) << "\n";
    std::cout << "RESP_PROJ=" << format_projection(r_idx) << "\n";

    std::cout << "EAT_RISK=" << final_eat_risk << "\n";
    std::cout << "EAT_CURRENT=" << e_idx.current_val << "\n";
    std::cout << "EAT_SLOPE_MONTH=" << e_idx.slope_day * 30.0 << "\n";
    std::cout << "EAT_DAYS_CRIT=" << e_idx.days_crit << "\n";
    std::cout << "SWAL_CURRENT=" << e_swal.current_val << "\n";
    std::cout << "WEIGHT_PCT_CURRENT=" << e_wpct.current_val << "\n";
    std::cout << "EAT_HISTORY=" << format_series(s_ieat) << "\n";
    std::cout << "EAT_PROJ=" << format_projection(e_idx) << "\n";

    std::cout << "EXPLANATION=" << exp_msg << "\n";
}