/* mkregion IN.txt OUT.rgn [-fast] [-threads 1..4] [-look x y z yaw pitch
 * OUT.ppm]. The region format is shared directly with the game. 'zone NAME x y
 * z' attaches a label to a flooded region. -check FILE also exports a
 * player graph for the kit. The region contains only the creature graph. */
#include "lighting.h"
#include "navigation.h"

// Compile entirely in memory; structural failures leave an older output intact.
int main(int argc, char **argv) {
  try {
    if (argc < 3)
      fail("usage: mkregion IN.txt OUT.rgn [-fast] [-threads 1..4] [-look x y "
           "z yaw pitch OUT.ppm]");
    file = argv[1];
    auto start = chrono::steady_clock::now();
    vector<View> views;
    string report;
    for (int i = 3; i < argc; i++) {
      string option = argv[i];
      if (option == "-check" && i + 1 < argc)
        report = argv[++i];
      else if (option == "-fast")
        fast = true;
      else if (option == "-threads" && i + 1 < argc) {
        workers = stoi(argv[++i]);
        if (workers < 1 || workers > 4)
          fail("expected 1..4 threads");
      } else if (option == "-look" && i + 6 < argc) {
        View v{};
        v.eye = {stod(argv[i + 1]), stod(argv[i + 2]), stod(argv[i + 3])};
        v.yaw = stod(argv[i + 4]);
        v.pitch = stod(argv[i + 5]);
        v.path = argv[i + 6];
        views.push_back(v);
        i += 6;
      } else
        fail("unknown or incomplete option " + option);
    }
    readScene();
    connect();
    drawGeometry();
    collision();
    walk::generate();
    bake();
    if (!views.empty())
      artwork::load();
    for (auto &v : views)
      look(v);
    save(argv[2]);
    cout
        << faces.size() << " faces, " << nodes.size() << " nodes, "
        << zones.size() << " zones, " << solids.size() << " solids, "
        << luxels.size() << " luxels, " << nav.size() << " nav, "
        << links.size() << " links, " << header.bytes << " bytes, " << warnings
        << " warnings, "
        << chrono::duration<double>(chrono::steady_clock::now() - start).count()
        << " s\n";
    if (!report.empty())
      walk::report(report);
  } catch (exception &e) {
    cerr << "mkregion: " << e.what() << "\n";
    return 1;
  }
}
