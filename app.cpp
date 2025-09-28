/* app.cpp — TEve-вкладки + маппинг без класса tiger + кластеры
   Tabs: Hits per DET, Clusters per DET, Nclusters per DET (fixed 0..12), Cluster width per DET, Summary

Сборка (пример):
  g++ -std=c++17 -Wall -Wextra -O2 -pthread -m64 -I/usr/local/include -I. -c app.cpp -o app.o
  g++ -std=c++17 -Wall -Wextra -O2 -pthread -m64 -I/usr/local/include -I. -c tigerHit.cpp -o tigerHit.o
  rootcling -f dict.cxx -c tigerHit.h LinkDef.h
  g++ -std=c++17 -Wall -Wextra -O2 -pthread -m64 -I/usr/local/include -I. -c dict.cxx -o dict.o
  g++ -std=c++17 -Wall -Wextra -O2 -pthread -m64 -I/usr/local/include -I. -o app app.o tigerHit.o dict.o \
      -L/usr/local/lib -Wl,-rpath,/usr/local/lib \
      -lGui -lCore -lImt -lRIO -lNet -lHist -lGraf -lGraf3d -lGpad -lROOTVecOps \
      -lTree -lTreePlayer -lRint -lPostscript -lMatrix -lPhysics -lMathCore \
      -lThread -lMultiProc -lROOTDataFrame -lEve -lGeom -lGed -lRGL -pthread -lm -ldl -rdynamic
*/

#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <map>
#include <unordered_map>
#include <set>
#include <random>
#include <algorithm>
#include <cmath>
#include <cctype>

// ROOT base
#include <TApplication.h>
#include <TCanvas.h>
#include <TH1I.h>
#include <TStyle.h>
#include <TSystem.h>
#include <TROOT.h>
#include <TPad.h>
#include <TString.h>
#include <TPaveText.h>
#include <TQObject.h>      // для Connect()

// TEve (вкладки)
#include <TEveManager.h>
#include <TEveBrowser.h>
#include <TEveWindow.h>
#include <TRootEmbeddedCanvas.h>
#include <TRootBrowser.h>
#include <TGClient.h>

// Ваши классы
#include "tigerHit.h"

// ------------------------------ Mapping loader -----------------------------------------
struct Mapping {
    // ключ = (tid << 8) | ch, значение = detID (0..255)
    std::unordered_map<unsigned int, unsigned int> tidch_to_det;

    static bool is_comment(const std::string& s) {
        size_t i = 0;
        while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
        if (i >= s.size()) return true;
        if (s[i] == '#') return true;
        if (i + 1 < s.size() && s[i] == '/' && s[i+1] == '/') return true;
        return false;
    }

    static void tokenize(const std::string& line, std::vector<std::string>& out) {
        out.clear();
        std::string tok;
        for (char c : line) {
            if (c == ',' || c == ';' || std::isspace(static_cast<unsigned char>(c))) {
                if (!tok.empty()) { out.push_back(tok); tok.clear(); }
            } else {
                tok.push_back(c);
            }
        }
        if (!tok.empty()) out.push_back(tok);
    }

    bool load(const char* path, size_t& n_ok, size_t& n_skip, size_t& n_bad) {
        tidch_to_det.clear();
        n_ok = n_skip = n_bad = 0;

        std::ifstream fin(path);
        if (!fin) return false;

        std::string line;
        std::vector<std::string> fields;

        while (std::getline(fin, line)) {
            if (is_comment(line)) { ++n_skip; continue; }
            tokenize(line, fields);
            if (fields.size() < 3) { ++n_bad; continue; }

            long long tid=-1, ch=-1, det=-1;
            try {
                tid = std::stoll(fields[0]);
                ch  = std::stoll(fields[1]);
                det = std::stoll(fields[2]);
            } catch (...) { ++n_bad; continue; }

            if (tid < 0 || tid > 255 || ch < 0 || ch > 255 || det < 0 || det > 255) {
                ++n_bad; continue;
            }

            unsigned int key = (static_cast<unsigned int>(tid) << 8) |
                               static_cast<unsigned int>(ch & 0xFFu);
            tidch_to_det[key] = static_cast<unsigned int>(det);
            ++n_ok;
        }
        return !tidch_to_det.empty();
    }

    bool find(unsigned char tid, unsigned short ch, unsigned int* MM /*size>=1*/) const {
        unsigned int key = (static_cast<unsigned int>(tid) << 8) |
                           static_cast<unsigned int>(ch & 0xFFu);
        auto it = tidch_to_det.find(key);
        if (it == tidch_to_det.end()) return false;
        if (MM) MM[0] = it->second; // detID
        return true;
    }
};

// --------------------------------------------------------------------------------------
// DET_ID через маппинг с резервом на det из самого хита.
// hit передаём по значению (геттеры tigerHit не const).
static int ResolveDetID(tigerHit hit, const Mapping* mp) {
    unsigned int MM[2] = {0, 0};
    if (mp && mp->find(hit.GetTID(),
                       static_cast<unsigned short>(hit.GetChannelID()),
                       MM)) {
        return static_cast<int>(MM[0]); // DET_ID из маппинга
    }
    int det = static_cast<int>(hit.GetMMID());   // fallback: что проставлено в хите
    if (det >= 0 && det <= 255) return det;
    return -1;
}

// --------------------------------------------------------------------------------------
// Кластер и его ширина
struct Cluster {
    int start_ch = -1;
    int end_ch   = -1;
    int width() const { return (start_ch >= 0 && end_ch >= start_ch) ? (end_ch - start_ch + 1) : 0; }
};

// Построение вектора пар: (DET_ID, vector<Cluster>) для одного события.
static void BuildClustersForEvent(
    const std::vector<tigerHit>& eventHits,
    const Mapping* mp,
    std::vector<std::pair<int, std::vector<Cluster>>>& out_pairs)
{
    out_pairs.clear();

    // 1) Сгруппируем уникальные каналы по детекторам
    std::map<int, std::set<int>> chansByDet;
    for (const auto& h_const : eventHits) {
        tigerHit h = h_const;                      // копия: геттеры не const
        int det = ResolveDetID(h, mp);
        if (det < 0 || det > 255) continue;
        int ch = static_cast<int>(h.GetChannelID());
        chansByDet[det].insert(ch);
    }

    // 2) Для каждого детектора построим кластеры как пробеги по соседним каналам
    out_pairs.reserve(chansByDet.size());
    for (auto& kv : chansByDet) {
        int det = kv.first;
        const std::set<int>& chans = kv.second;

        std::vector<Cluster> clusters;
        if (!chans.empty()) {
            Cluster cur;
            cur.start_ch = cur.end_ch = *chans.begin();
            int prev = cur.start_ch;

            auto it = chans.begin();
            ++it;
            for (; it != chans.end(); ++it) {
                int ch = *it;
                if (ch == prev + 1) {
                    cur.end_ch = ch;           // продолжаем кластер
                } else {
                    clusters.push_back(cur);   // закрываем и начинаем новый
                    cur.start_ch = cur.end_ch = ch;
                }
                prev = ch;
            }
            clusters.push_back(cur); // последний
        }
        out_pairs.emplace_back(det, std::move(clusters));
    }
}

// --------------------------------------------------------------------------------------
// Создаёт вкладку (tab) справа в TEveBrowser и возвращает встроенный TCanvas.
static TCanvas* MakeTabCanvas(const char* tabTitle, int w = 1200, int h = 800) {
    TEveBrowser* br = gEve->GetBrowser();
    br->StartEmbedding(TRootBrowser::kRight);
    TCanvas* c = new TCanvas(Form("c_%s", tabTitle), tabTitle, w, h);
    br->StopEmbedding(tabTitle);
    return c;
}

// --------------------------------------------------------------------------------------
// ХИСТОГРАММЫ: "#hits per event" для каждого DET_ID.
static void DrawHitsPerEventByDet_AllEvents(
    const std::vector<std::vector<tigerHit>>& events,
    const Mapping* mp,
    TCanvas* targetCanvas,
    const std::vector<int>& detIDsWanted = std::vector<int>{}
) {
    if (!targetCanvas) return;

    // 1) Собираем множество детекторов
    std::set<int> detSet;
    if (!detIDsWanted.empty()) {
        detSet.insert(detIDsWanted.begin(), detIDsWanted.end());
    } else {
        for (const auto& ev : events) {
            for (const auto& h_const : ev) {
                tigerHit h = h_const;
                int det = ResolveDetID(h, mp);
                if (det >= 0 && det <= 255) detSet.insert(det);
            }
        }
    }
    if (detSet.empty()) return;

    // 2) Найдём максимум хитов в событии по каждому детектору
    std::map<int,int> maxCountByDet;
    std::map<int,int> counts;
    for (const auto& ev : events) {
        counts.clear();
        for (const auto& h_const : ev) {
            tigerHit h = h_const; // копия
            int det = ResolveDetID(h, mp);
            if (det >= 0 && det <= 255 && detSet.count(det)) counts[det]++;
        }
        for (int det : detSet) {
            int c = counts.count(det) ? counts[det] : 0;
            auto& mx = maxCountByDet[det];
            if (c > mx) mx = c;
        }
    }

    // 3) Гистограммы 0..max
    std::map<int, TH1I*> hists;
    for (int det : detSet) {
        int nb = std::max(1, maxCountByDet[det] + 1);
        auto* h = new TH1I(
            Form("hHitsPerEvent_DET%d", det),
            Form("Hits per event for DET %d;#hits in event;#events", det),
            nb, -0.5, nb - 0.5
        );
        hists[det] = h;
    }

    // 4) Заполнение
    for (const auto& ev : events) {
        counts.clear();
        for (const auto& h_const : ev) {
            tigerHit h = h_const;
            int det = ResolveDetID(h, mp);
            if (det >= 0 && det <= 255 && detSet.count(det)) counts[det]++;
        }
        for (int det : detSet) {
            int c = counts.count(det) ? counts[det] : 0;
            hists[det]->Fill(c);
        }
    }

    // 5) Рисуем
    gStyle->SetOptStat(1110);
    targetCanvas->cd();
    const int nDet = static_cast<int>(detSet.size());
    int cols = (nDet >= 6) ? 3 : std::min(3, nDet);
    int rows = static_cast<int>(std::ceil(nDet / double(cols)));
    if (rows < 1) rows = 1;

    targetCanvas->Clear();
    targetCanvas->Divide(cols, rows);

    int pad = 1;
    for (int det : detSet) {
        targetCanvas->cd(pad++);
        auto* h = hists[det];
        h->SetFillColor(38);
        h->SetLineColor(kBlack);
        h->Draw("hist");
        gPad->SetGrid();
    }
    targetCanvas->Update();
}

// --------------------------------------------------------------------------------------
// ХИСТОГРАММЫ: "#clusters per event" (автомасштаб) для каждого DET_ID.
static void DrawClustersPerEventByDet_AllEvents(
    const std::vector<std::vector<tigerHit>>& events,
    const Mapping* mp,
    TCanvas* targetCanvas,
    const std::vector<int>& detIDsWanted = std::vector<int>{}
) {
    if (!targetCanvas) return;

    // Собираем множество детекторов
    std::set<int> detSet;
    if (!detIDsWanted.empty()) {
        detSet.insert(detIDsWanted.begin(), detIDsWanted.end());
    } else {
        for (const auto& ev : events) {
            for (const auto& h_const : ev) {
                tigerHit h = h_const;
                int det = ResolveDetID(h, mp);
                if (det >= 0 && det <= 255) detSet.insert(det);
            }
        }
    }
    if (detSet.empty()) return;

    // Первый проход: макс. число кластеров
    std::map<int,int> maxClustersByDet;
    std::vector<std::pair<int, std::vector<Cluster>>> detClusters;

    for (const auto& ev : events) {
        detClusters.clear();
        BuildClustersForEvent(ev, mp, detClusters);

        for (int det : detSet) {
            int ncl = 0;
            for (const auto& p : detClusters) {
                if (p.first == det) { ncl = static_cast<int>(p.second.size()); break; }
            }
            auto& mx = maxClustersByDet[det];
            if (ncl > mx) mx = ncl;
        }
    }

    // Гистограммы 0..max
    std::map<int, TH1I*> hists;
    for (int det : detSet) {
        int nb = std::max(1, maxClustersByDet[det] + 1);
        auto* h = new TH1I(
            Form("hClustersPerEvent_DET%d", det),
            Form("Clusters per event for DET %d;#clusters in event;#events", det),
            nb, -0.5, nb - 0.5
        );
        hists[det] = h;
    }

    // Второй проход: наполняем
    for (const auto& ev : events) {
        detClusters.clear();
        BuildClustersForEvent(ev, mp, detClusters);

        for (int det : detSet) {
            int ncl = 0;
            for (const auto& p : detClusters) {
                if (p.first == det) { ncl = static_cast<int>(p.second.size()); break; }
            }
            hists[det]->Fill(ncl);
        }
    }

    // Рисуем
    gStyle->SetOptStat(1110);
    targetCanvas->cd();
    const int nDet = static_cast<int>(detSet.size());
    int cols = (nDet >= 6) ? 3 : std::min(3, nDet);
    int rows = static_cast<int>(std::ceil(nDet / double(cols)));
    if (rows < 1) rows = 1;

    targetCanvas->Clear();
    targetCanvas->Divide(cols, rows);

    int pad = 1;
    for (int det : detSet) {
        targetCanvas->cd(pad++);
        auto* h = hists[det];
        h->SetFillColor(30);
        h->SetLineColor(kBlack);
        h->Draw("hist");
        gPad->SetGrid();
    }
    targetCanvas->Update();
}

// --------------------------------------------------------------------------------------
// ХИСТОГРАММЫ: "#clusters per event" с фиксированной шкалой 0..12 (шаг 1)
static void DrawClustersFixedScale(
    const std::vector<std::vector<tigerHit>>& events,
    const Mapping* mp,
    TCanvas* targetCanvas,
    const std::vector<int>& detIDsWanted = std::vector<int>{}
) {
    if (!targetCanvas) return;

    std::set<int> detSet;
    if (!detIDsWanted.empty()) {
        detSet.insert(detIDsWanted.begin(), detIDsWanted.end());
    } else {
        for (const auto& ev : events) {
            for (const auto& h_const : ev) {
                tigerHit h = h_const;
                int det = ResolveDetID(h, mp);
                if (det >= 0 && det <= 255) detSet.insert(det);
            }
        }
    }
    if (detSet.empty()) return;

    // Создаём гистограммы с фиксированной шкалой 0..12
    std::map<int, TH1I*> hists;
    for (int det : detSet) {
        auto* h = new TH1I(
            Form("hClustersFixed_DET%d", det),
            Form("Clusters per event (0..12) DET %d;#clusters in event;#events", det),
            13, -0.5, 12.5
        );
        hists[det] = h;
    }

    // Заполняем
    std::vector<std::pair<int, std::vector<Cluster>>> detClusters;
    for (const auto& ev : events) {
        detClusters.clear();
        BuildClustersForEvent(ev, mp, detClusters);

        for (int det : detSet) {
            int ncl = 0;
            for (const auto& p : detClusters) {
                if (p.first == det) { ncl = static_cast<int>(p.second.size()); break; }
            }
            if (ncl > 12) ncl = 12; // всё большее — в последний бин
            hists[det]->Fill(ncl);
        }
    }

    // Рисуем
    gStyle->SetOptStat(1110);
    targetCanvas->cd();
    const int nDet = static_cast<int>(detSet.size());
    int cols = (nDet >= 6) ? 3 : std::min(3, nDet);
    int rows = static_cast<int>(std::ceil(nDet / double(cols)));
    if (rows < 1) rows = 1;

    targetCanvas->Clear();
    targetCanvas->Divide(cols, rows);

    int pad = 1;
    for (int det : detSet) {
        targetCanvas->cd(pad++);
        auto* h = hists[det];
        h->SetFillColor(46);
        h->SetLineColor(kBlack);
        h->Draw("hist");
        gPad->SetGrid();
    }
    targetCanvas->Update();
}

// --------------------------------------------------------------------------------------
// ХИСТОГРАММЫ: "cluster width" для каждого DET_ID (по всем кластерам всех событий).
static void DrawClusterWidthByDet_AllEvents(
    const std::vector<std::vector<tigerHit>>& events,
    const Mapping* mp,
    TCanvas* targetCanvas,
    const std::vector<int>& detIDsWanted = std::vector<int>{}
) {
    if (!targetCanvas) return;

    // Собираем множество детекторов
    std::set<int> detSet;
    if (!detIDsWanted.empty()) {
        detSet.insert(detIDsWanted.begin(), detIDsWanted.end());
    } else {
        for (const auto& ev : events) {
            for (const auto& h_const : ev) {
                tigerHit h = h_const;
                int det = ResolveDetID(h, mp);
                if (det >= 0 && det <= 255) detSet.insert(det);
            }
        }
    }
    if (detSet.empty()) return;

    // Найдём максимальную ширину, чтобы выставить бины
    std::map<int,int> maxWidthByDet;
    std::vector<std::pair<int, std::vector<Cluster>>> detClusters;

    for (const auto& ev : events) {
        detClusters.clear();
        BuildClustersForEvent(ev, mp, detClusters);
        for (const auto& p : detClusters) {
            int det = p.first;
            if (!detSet.count(det)) continue;
            for (const auto& cl : p.second) {
                int w = cl.width();
                if (w > maxWidthByDet[det]) maxWidthByDet[det] = w;
            }
        }
    }

    // Создаём гистограммы ширин (от 0.5 до max+0.5, чтобы центры были в целых)
    std::map<int, TH1I*> hists;
    for (int det : detSet) {
        int maxw = std::max(1, maxWidthByDet[det]);
        auto* h = new TH1I(
            Form("hClusterWidth_DET%d", det),
            Form("Cluster width for DET %d;cluster width;#clusters", det),
            maxw, 0.5, maxw + 0.5
        );
        hists[det] = h;
    }

    // Наполняем гистограммы
    for (const auto& ev : events) {
        detClusters.clear();
        BuildClustersForEvent(ev, mp, detClusters);
        for (const auto& p : detClusters) {
            int det = p.first;
            if (!detSet.count(det)) continue;
            for (const auto& cl : p.second) {
                hists[det]->Fill(cl.width());
            }
        }
    }

    // Рисуем
    gStyle->SetOptStat(1110);
    targetCanvas->cd();
    const int nDet = static_cast<int>(detSet.size());
    int cols = (nDet >= 6) ? 3 : std::min(3, nDet);
    int rows = static_cast<int>(std::ceil(nDet / double(cols)));
    if (rows < 1) rows = 1;

    targetCanvas->Clear();
    targetCanvas->Divide(cols, rows);

    int pad = 1;
    for (int det : detSet) {
        targetCanvas->cd(pad++);
        auto* h = hists[det];
        h->SetFillColor(41);
        h->SetLineColor(kBlack);
        h->Draw("hist");
        gPad->SetGrid();
    }
    targetCanvas->Update();
}

// --------------------------------------------------------------------------------------
// ДЕМО-ДАННЫЕ (можно заменить на ваш загрузчик)
static std::vector<std::vector<tigerHit>>
BuildDemoEvents(unsigned nEvents = 200, unsigned seed = 42)
{
    std::mt19937 rng(seed);

    const std::vector<int> detIDs = {20, 21, 22, 23, 24, 25};
    const std::map<int, double> meanHits {
        {20, 3.0}, {21, 4.0}, {22, 2.0}, {23, 1.0}, {24, 5.0}, {25, 6.0}
    };

    std::vector<std::vector<tigerHit>> events;
    events.reserve(nEvents);

    unsigned int  nextStrip = 0;
    unsigned char nextCh    = 0;
    unsigned char nextTID   = 0;

    for (unsigned ev = 0; ev < nEvents; ++ev) {
        std::vector<tigerHit> evHits;

        for (int det : detIDs) {
            const double mu = meanHits.at(det);
            std::poisson_distribution<int> pois(mu);
            int nHits = std::max(0, pois(rng));

            for (int i = 0; i < nHits; ++i) {
                tigerHit h(
                    /*gemrocID*/ 0,
                    /*tigerID */ nextTID,
                    /*chID   */ nextCh++,
                    /*frID   */ ev,
                    /*tCoarse*/ ev * 100 + i,
                    /*tFine  */ (i % 1024),
                    /*eFine  */ (100 + (i % 500))
                );
                h.SetMM(static_cast<unsigned char>(det), nextStrip++);
                evHits.push_back(h);

                if (nextCh > 63) nextCh = 0;
                if (nextTID == 255) nextTID = 0; else ++nextTID;
            }
        }
        events.push_back(std::move(evHits));
    }

    return events;
}

// --------------------------------------------------------------------------------------
int main(int argc, char** argv)
{
    TApplication app("TigerApp", &argc, argv);

    TEveManager::Create();

    // Завершать цикл при закрытии главного окна EVE
    if (gEve && gEve->GetBrowser() && gEve->GetBrowser()->GetMainFrame()) {
        if (TQObject* q = dynamic_cast<TQObject*>(gEve->GetBrowser()->GetMainFrame())) {
            q->Connect("CloseWindow()", "TSystem", gSystem, "ExitLoop()");
        }
    }

    // 1) Загружаем маппинг
    const char* mappingPath = "Mapping/map-tiger-20250712.txt";
    Mapping mp;
    size_t n_ok=0, n_skip=0, n_bad=0;

    if (gSystem->AccessPathName(mappingPath, kReadPermission) == false) {
        if (!mp.load(mappingPath, n_ok, n_skip, n_bad)) {
            std::cerr << "[app] ERROR: не удалось разобрать маппинг " << mappingPath << "\n";
        } else {
            std::cout << "[app] Mapping loaded from " << mappingPath
                      << " (entries=" << mp.tidch_to_det.size() << ")\n";
        }
    } else {
        std::cerr << "[app] ERROR: mapping file not found at " << mappingPath << "\n";
    }

    // 2) События (замените на вашу загрузку при необходимости)
    auto events = BuildDemoEvents(200);

    // 3) Вкладка: гистограммы по хитам
    TCanvas* cHits = MakeTabCanvas("Hits per DET", 1200, 800);
    DrawHitsPerEventByDet_AllEvents(events, &mp, cHits, /*detIDsWanted*/{});

    // 4) Вкладка: кластеры (число кластеров в событии, автошкала)
    TCanvas* cClusters = MakeTabCanvas("Clusters per DET", 1200, 800);
    DrawClustersPerEventByDet_AllEvents(events, &mp, cClusters, /*detIDsWanted*/{});

    // 5) Вкладка: число кластеров в событии с фиксированной шкалой 0..12
    TCanvas* cNclusters = MakeTabCanvas("Nclusters per DET", 1200, 800);
    DrawClustersFixedScale(events, &mp, cNclusters, /*detIDsWanted*/{});

    // 6) Вкладка: ширина кластеров по DET
    TCanvas* cClWidth = MakeTabCanvas("Cluster width per DET", 1200, 800);
    DrawClusterWidthByDet_AllEvents(events, &mp, cClWidth, /*detIDsWanted*/{});

    // 7) Вкладка: Summary
    TCanvas* cInfo = MakeTabCanvas("Summary", 900, 600);
    cInfo->cd();
    TPaveText* info = new TPaveText(0.1, 0.1, 0.9, 0.9, "NDC");
    info->SetTextAlign(12);
    info->SetFillColor(0);
    info->AddText(Form("Mapping file: %s", mappingPath));
    info->AddText(Form("Parsed OK entries: %zu", n_ok));
    info->AddText(Form("Skipped (comments/empty): %zu", n_skip));
    info->AddText(Form("Bad lines: %zu", n_bad));
    info->AddText(Form("Total (TID,CH)->DET entries: %zu", mp.tidch_to_det.size()));
    info->AddText("Clusters: runs of adjacent channels per DET in each event.");
    info->AddText("Nclusters per DET: fixed axis 0..12.");
    info->AddText("Width = end_ch - start_ch + 1.");
    info->Draw();
    cInfo->Update();

    gEve->Redraw3D(kTRUE);
    app.Run();
    return 0;
}
