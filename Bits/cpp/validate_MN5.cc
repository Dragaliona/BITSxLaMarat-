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
#include <random>
#include <limits>

#ifdef _OPENMP
#include <omp.h>
#endif

struct Point { double day, val; };
struct Prior { double mean_slope = -0.05, std_slope = 0.05; };

struct Trajectory {
    std::string id;
    int subgroup;
    std::vector<Point> pts;
};

struct MetricEval {
    double mae = 0.0;
    double ci_low = 0.0;
    double ci_high = 0.0;
    double baseline_mae = 0.0;
    double avg_horizon_days = 0.0;
    int n_patients = 0;
};

double clamp_val(double v, double lo, double hi) {
    return std::max(lo, std::min(hi, v));
}

// Predicció d'un punt futur t_target a partir de l'historial [0 .. n-2]
void predict_point(const std::vector<Point>& hist, const Prior& prior,
                   double t_target, double lambda, double k, double z,
                   double min_v, double max_v,
                   double& out_mid, double& out_opt, double& out_pess) {
    int n = (int)hist.size();
    double last_day = hist.back().day;
    double current_val = hist.back().val;
    double dt = t_target - last_day;

    double beta_pac = prior.mean_slope;
    if (n >= 2) {
        double sum_w = 0.0, sum_wt = 0.0, sum_wy = 0.0;
        for (const auto& p : hist) {
            double w = std::exp(-lambda * (last_day - p.day));
            sum_w += w;
            sum_wt += w * p.day;
            sum_wy += w * p.val;
        }
        double mt = sum_wt / sum_w;
        double my = sum_wy / sum_w;
        double num = 0.0, den = 0.0;
        for (const auto& p : hist) {
            double w = std::exp(-lambda * (last_day - p.day));
            num += w * (p.day - mt) * (p.val - my);
            den += w * (p.day - mt) * (p.day - mt);
        }
        if (den > 1e-6) beta_pac = num / den;
    }

    double alpha = (double)std::max(0, n - 1) / (std::max(0, n - 1) + k);
    double beta_comb = alpha * beta_pac + (1.0 - alpha) * prior.mean_slope;
    double slope_day = std::min(0.0, beta_comb);

    double unc = prior.std_slope * (1.0 - 0.5 * alpha);
    double slope_opt  = std::min(0.0, slope_day + z * unc);
    double slope_pess = slope_day - z * unc;

    out_mid  = clamp_val(current_val + slope_day  * dt, min_v, max_v);
    out_opt  = clamp_val(current_val + slope_opt  * dt, min_v, max_v);
    out_pess = clamp_val(current_val + slope_pess * dt, min_v, max_v);
}

// Calcula l'error MAE sobre un conjunt de trajectòries (amaga l'última visita)
double compute_mae(const std::vector<Trajectory>& data,
                   const std::unordered_map<int, Prior>& metric_priors,
                   double lambda, double k, double min_v, double max_v) {
    if (data.empty()) return 0.0;
    double total_err = 0.0;
    for (const auto& tr : data) {
        std::vector<Point> hist(tr.pts.begin(), tr.pts.end() - 1);
        Point target = tr.pts.back();
        Prior pr;
        auto it = metric_priors.find(tr.subgroup);
        if (it != metric_priors.end()) pr = it->second;

        double mid, opt, pess;
        predict_point(hist, pr, target.day, lambda, k, 1.0, min_v, max_v, mid, opt, pess);
        total_err += std::abs(mid - target.val);
    }
    return total_err / (double)data.size();
}

// Executa Bootstrap (B = 10.000) en paral·lel amb OpenMP per obtenir IC 95%
MetricEval evaluate_with_bootstrap(const std::vector<Trajectory>& data,
                                   const std::unordered_map<int, Prior>& metric_priors,
                                   double lambda, double k, double min_v, double max_v,
                                   int B = 1000000) {
    MetricEval res;
    int N = (int)data.size();
    res.n_patients = N;
    if (N == 0) return res;

    std::vector<double> errors(N, 0.0);
    double sum_err = 0.0, sum_base = 0.0, sum_dt = 0.0;

    for (int i = 0; i < N; ++i) {
        std::vector<Point> hist(data[i].pts.begin(), data[i].pts.end() - 1);
        Point target = data[i].pts.back();
        Prior pr;
        auto it = metric_priors.find(data[i].subgroup);
        if (it != metric_priors.end()) pr = it->second;

        double mid, opt, pess;
        predict_point(hist, pr, target.day, lambda, k, 1.0, min_v, max_v, mid, opt, pess);

        errors[i] = std::abs(mid - target.val);
        sum_err  += errors[i];
        sum_base += std::abs(hist.back().val - target.val); // Baseline: assumir que no canvia
        sum_dt   += (target.day - hist.back().day);
    }

    res.mae = sum_err / N;
    res.baseline_mae = sum_base / N;
    res.avg_horizon_days = sum_dt / N;

    std::vector<double> boot_means(B, 0.0);

    #pragma omp parallel
    {
        int tid = 0;
        #ifdef _OPENMP
        tid = omp_get_thread_num();
        #endif
        std::mt19937_64 rng(20261212ULL + (unsigned long long)tid * 1337ULL);
        std::uniform_int_distribution<int> dist(0, N - 1);

        #pragma omp for schedule(static)
        for (int b = 0; b < B; ++b) {
            double b_sum = 0.0;
            for (int i = 0; i < N; ++i) {
                b_sum += errors[dist(rng)];
            }
            boot_means[b] = b_sum / N;
        }
    }

    std::sort(boot_means.begin(), boot_means.end());
    res.ci_low  = boot_means[(int)(0.025 * B)];
    res.ci_high = boot_means[(int)(0.975 * B)];
    return res;
}

int main() {
    int n_threads = 1;
    #ifdef _OPENMP
    n_threads = omp_get_max_threads();
    #endif

    std::cout << "=================================================================\n";
    std::cout << "  OPTIMITZADOR & VALIDADOR CLINIC (OpenMP threads: " << n_threads << ")\n";
    std::cout << "=================================================================\n";

    // 1. Carregar priors.txt
    std::unordered_map<std::string, std::unordered_map<int, Prior>> priors;
    {
        std::ifstream pin("priors.txt");
        if (!pin) {
            std::cerr << "ERROR: No s'ha trobat priors.txt\n";
            return 1;
        }
        int g, cnt;
        std::string m;
        double mean_s, std_s;
        while (pin >> g >> m >> mean_s >> std_s >> cnt) {
            priors[m][g] = {mean_s, std_s};
        }
    }

    // 2. Llegir patients_clean.csv i agrupar per SubjectID
    struct RawPatient {
        int subgroup = 4;
        std::vector<Point> iresp, ieat, fvc, swal, wpct;
    };
    std::unordered_map<std::string, RawPatient> db;

    {
        std::ifstream in("patients_clean.csv");
        if (!in) {
            std::cerr << "ERROR: No s'ha trobat patients_clean.csv\n";
            return 1;
        }
        std::string line;
        std::getline(in, line); // Capçalera
        while (std::getline(in, line)) {
            std::stringstream ss(line);
            std::string cell;
            std::vector<std::string> c;
            while (std::getline(ss, cell, ',')) c.push_back(cell);
            if (c.size() < 13) continue;

            std::string id = c[0];
            int sub = std::stoi(c[1]);
            if (sub < 1 || sub > 4) continue; // Ignorar pacients sintètics fora de subgrup

            double day   = std::stod(c[4]);
            double fvc   = std::stod(c[5]);
            double iresp = std::stod(c[7]);
            double swal  = std::stod(c[8]);
            double wpct  = std::stod(c[10]);
            double ieat  = std::stod(c[11]);

            auto& p = db[id];
            p.subgroup = sub;
            if (iresp >= 0) p.iresp.push_back({day, iresp});
            if (ieat  >= 0) p.ieat.push_back({day, ieat});
            if (fvc   >= 0) p.fvc.push_back({day, fvc});
            if (swal  >= 0) p.swal.push_back({day, swal});
            if (wpct  >= 0) p.wpct.push_back({day, wpct});
        }
    }

    // Construir datasets de backtesting (pacients amb >= 4 visites i últim interval > 0 dies)
    auto build_dataset = [&](auto getter) {
        std::vector<Trajectory> ds;
        for (auto& kv : db) {
            auto pts = getter(kv.second);
            std::sort(pts.begin(), pts.end(), [](const Point& a, const Point& b) {
                return a.day < b.day;
            });
            if (pts.size() >= 4 && (pts.back().day - pts[pts.size() - 2].day) >= 7.0) {
                ds.push_back({kv.first, kv.second.subgroup, pts});
            }
        }
        return ds;
    };

    auto ds_resp = build_dataset([](const RawPatient& p) { return p.iresp; });
    auto ds_eat  = build_dataset([](const RawPatient& p) { return p.ieat;  });
    auto ds_fvc  = build_dataset([](const RawPatient& p) { return p.fvc;   });
    auto ds_swal = build_dataset([](const RawPatient& p) { return p.swal;  });
    auto ds_wpct = build_dataset([](const RawPatient& p) { return p.wpct;  });

    std::cout << "Pacients avaluables (>=4 visites):\n"
              << "  - Index Respiracio : " << ds_resp.size() << " pacients\n"
              << "  - Index Nutricio   : " << ds_eat.size()  << " pacients\n"
              << "  - FVC%             : " << ds_fvc.size()  << " pacients\n"
              << "  - Swallowing       : " << ds_swal.size() << " pacients\n"
              << "  - Weight%          : " << ds_wpct.size() << " pacients\n\n";

    // 3. FASE 1: GRID SEARCH EN PARAL·LEL (H x k)
    std::vector<double> H_grid = {30.0, 45.0, 60.0, 90.0, 120.0, 150.0, 180.0, 210.0, 240.0, 270.0, 300.0, 360.0, 450.0, 540.0, 720.0, 1000.0};
    std::vector<double> k_grid = {0.5, 0.75, 1.0, 1.25, 1.5, 1.75, 2.0, 2.5, 3.0, 3.5, 4.0, 5.0, 6.0, 8.0, 10.0};

    struct GridResult {
        double H, lambda, k;
        double mae_resp, mae_eat, mae_combined;
    };
    std::vector<GridResult> results(H_grid.size() * k_grid.size());

    #pragma omp parallel for collapse(2) schedule(dynamic)
    for (size_t ih = 0; ih < H_grid.size(); ++ih) {
        for (size_t ik = 0; ik < k_grid.size(); ++ik) {
            double H = H_grid[ih];
            double lam = std::log(2.0) / H;
            double k = k_grid[ik];

            double m_r = compute_mae(ds_resp, priors["INDEX_RESP"], lam, k, 0.0, 100.0);
            double m_e = compute_mae(ds_eat,  priors["INDEX_EAT"],  lam, k, 0.0, 100.0);
            double m_c = 0.5 * (m_r + m_e);

            results[ih * k_grid.size() + ik] = {H, lam, k, m_r, m_e, m_c};
        }
    }

    auto best_it = std::min_element(results.begin(), results.end(),
        [](const GridResult& a, const GridResult& b) {
            return a.mae_combined < b.mae_combined;
        });

    GridResult best = *best_it;

    std::cout << std::fixed << std::setprecision(4);
    std::cout << "--- FASE 1: RESULTATS OPTIMITZACIO (GRID SEARCH) ---\n";
    std::cout << "  Vida mitjana optima (H*) : " << std::setprecision(1) << best.H << " dies\n";
    std::cout << "  Decaiment optim (lambda*): " << std::setprecision(6) << best.lambda << "\n";
    std::cout << "  Prudencia optima (k*)    : " << std::setprecision(2) << best.k << "\n";
    std::cout << "  MAE combinat minim       : " << std::setprecision(3) << best.mae_combined << " punts (escala 0-100)\n\n";

    // 4. FASE 2: VALIDACIO BOOTSTRAP (10.000 REMOSTREJOS)
    std::cout << "--- FASE 2: VALIDACIO ESTADISTICA (BOOTSTRAP B=10.000) ---\n";
    auto ev_resp = evaluate_with_bootstrap(ds_resp, priors["INDEX_RESP"], best.lambda, best.k, 0.0, 100.0);
    auto ev_eat  = evaluate_with_bootstrap(ds_eat,  priors["INDEX_EAT"],  best.lambda, best.k, 0.0, 100.0);
    auto ev_fvc  = evaluate_with_bootstrap(ds_fvc,  priors["FVC"],        best.lambda, best.k, 0.0, 160.0);
    auto ev_swal = evaluate_with_bootstrap(ds_swal, priors["SWALLOWING"], best.lambda, best.k, 0.0, 4.0);
    auto ev_wpct = evaluate_with_bootstrap(ds_wpct, priors["WEIGHT_PCT"], best.lambda, best.k, 0.0, 150.0);

    auto print_eval = [](const std::string& name, const std::string& unit, const MetricEval& ev) {
        double imp = ((ev.baseline_mae - ev.mae) / std::max(1e-6, ev.baseline_mae)) * 100.0;
        std::cout << std::left << std::setw(18) << name
                  << " | MAE: " << std::right << std::setw(6) << std::setprecision(2) << ev.mae
                  << " [IC95%: " << std::setw(5) << ev.ci_low << " - " << std::setw(5) << ev.ci_high << "] " << unit
                  << " | Horitzo mig: " << std::setw(5) << std::setprecision(1) << ev.avg_horizon_days << "d"
                  << " | Millora vs Estatic: +" << std::setprecision(1) << imp << "%\n";
    };

    print_eval("Index Respiracio", "pts", ev_resp);
    print_eval("Index Nutricio",   "pts", ev_eat);
    print_eval("FVC%",             "%  ", ev_fvc);
    print_eval("Swallowing",       "pts", ev_swal);
    print_eval("Weight%",          "%  ", ev_wpct);
    std::cout << "\n";

    // 5. CALIBRATGE DEL CON D'INCERTESA (z*) PER COBERTURA ~80%
    std::vector<double> z_grid = {1.0, 1.5, 2.0, 2.5, 3.0, 3.5, 4.0, 4.5, 5.0, 5.5, 6.0};
    double best_z = 1.0, best_cov_diff = 1e9, best_cov_resp = 0.0, best_cov_eat = 0.0;

    auto calc_coverage = [&](const std::vector<Trajectory>& data,
                             const std::unordered_map<int, Prior>& metric_priors,
                             double z, double min_v, double max_v) {
        if (data.empty()) return 0.0;
        int inside = 0;
        for (const auto& tr : data) {
            std::vector<Point> hist(tr.pts.begin(), tr.pts.end() - 1);
            Point target = tr.pts.back();
            Prior pr;
            auto it = metric_priors.find(tr.subgroup);
            if (it != metric_priors.end()) pr = it->second;

            double mid, opt, pess;
            predict_point(hist, pr, target.day, best.lambda, best.k, z, min_v, max_v, mid, opt, pess);
            if (target.val >= pess - 1e-6 && target.val <= opt + 1e-6) inside++;
        }
        return (100.0 * inside) / (double)data.size();
    };

    for (double z : z_grid) {
        double cov_r = calc_coverage(ds_resp, priors["INDEX_RESP"], z, 0.0, 100.0);
        double cov_e = calc_coverage(ds_eat,  priors["INDEX_EAT"],  z, 0.0, 100.0);
        double avg_cov = 0.5 * (cov_r + cov_e);
        double diff = std::abs(avg_cov - 80.0);
        if (diff < best_cov_diff) {
            best_cov_diff = diff;
            best_z = z;
            best_cov_resp = cov_r;
            best_cov_eat = cov_e;
        }
    }

    std::cout << "--- FASE 3: CALIBRATGE CON D'INCERTESA ---\n";
    std::cout << "  Factor z* optim          : " << std::setprecision(2) << best_z << "\n";
    std::cout << "  Cobertura real Respiracio: " << std::setprecision(1) << best_cov_resp << "%\n";
    std::cout << "  Cobertura real Nutricio  : " << std::setprecision(1) << best_cov_eat  << "%\n\n";

    std::cout << "=================================================================\n";
    std::cout << "  LINIA PER COPIAR A predictor.cc (Funció run_wls_shrinkage):\n";
    std::cout << "  double lambda = " << std::setprecision(6) << best.lambda
              << ", double k = " << std::setprecision(2) << best.k
              << ", double z = " << std::setprecision(2) << best_z << "\n";
    std::cout << "=================================================================\n";

    return 0;
}
