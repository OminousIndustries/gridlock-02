#pragma once
#include <fstream>
#include <filesystem>
#include <sstream>
#include <set>

struct PerformanceOverlay {
  std::string cpu = "CPU", gpu = "GPU", tempPath;
  double last = 0, lastCPU = 0, fps = 0, usage = 0;
  int frames = 0;
  const long cores = std::max(1L, sysconf(_SC_NPROCESSORS_ONLN));
  long long lastRender = -1, lastTotal = 0, lastIdle = 0;
  double gpuLoad = -1, cpuLoad = -1, cpuMHz = -1, gpuMHz = -1, temp = -1, memory = -1;

  static long long number(const std::string &path) {
    long long value;
    return std::ifstream(path) >> value ? value : -1;
  }

  PerformanceOverlay() {
    std::ifstream info("/proc/cpuinfo");
    std::string line;
    while (std::getline(info, line)) {
      if (line.find("model name") != 0) continue;
      auto start = line.find(": ");
      if (start != std::string::npos) cpu = line.substr(start + 2);
      break;
    }
    if (auto name = glGetString(GL_RENDERER)) gpu = reinterpret_cast<const char *>(name);
    for (auto name : {&cpu, &gpu}) {
      for (auto marker : {"(R)", "(TM)", "Mesa "}) {
        auto pos = name->find(marker);
        if (pos != std::string::npos) name->erase(pos, strlen(marker));
      }
    }
    auto end = cpu.find(" CPU @");
    if (end != std::string::npos) cpu.resize(end);
    end = gpu.find(" (");
    if (end != std::string::npos) gpu.resize(end);
    std::error_code ec;
    for (auto &entry : std::filesystem::directory_iterator("/sys/class/hwmon", ec)) {
      std::string base = entry.path().string();
      std::string name;
      std::ifstream(base + "/name") >> name;
      if (name == "coretemp") tempPath = base + "/temp1_input";
    }
  }

  static double cpuSeconds() {
    timespec stamp{};
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &stamp);
    return stamp.tv_sec + stamp.tv_nsec * 1e-9;
  }

  void sampleCPU() {
    long long sum = 0, count = 0;
    for (long i = 0; i < cores; ++i) {
      auto khz = number(fmt("/sys/devices/system/cpu/cpu%ld/cpufreq/scaling_cur_freq", i));
      if (khz > 0) { sum += khz; ++count; }
    }
    cpuMHz = count ? sum / (1000. * count) : -1;
    temp = tempPath.empty() ? -1 : number(tempPath) / 1000.;
    std::ifstream stat("/proc/stat");
    std::string label;
    long long user, nice, system, idle, io, irq, soft, steal;
    cpuLoad = -1;
    if (stat >> label >> user >> nice >> system >> idle >> io >> irq >> soft >> steal) {
      long long total = user + nice + system + idle + io + irq + soft + steal;
      if (lastTotal && total > lastTotal)
        cpuLoad = std::clamp(100. * (1. - double(idle + io - lastIdle) / (total - lastTotal)), 0., 100.);
      lastTotal = total;
      lastIdle = idle + io;
    } else lastTotal = 0;
  }

  // One DRM client can appear under several duplicated file descriptors.
  // Count its render engine time and shared allocations only once.
  void sampleGPU(double elapsed) {
    std::set<std::string> seen;
    long long render = 0;
    memory = gpuMHz = gpuLoad = -1;
    std::error_code ec;
    for (auto &entry : std::filesystem::directory_iterator("/proc/self/fdinfo", ec)) {
      std::ifstream info(entry.path());
      std::string line, client, pci;
      long long ns = -1, kib = -1;
      while (std::getline(info, line)) {
        if (line.compare(0, 4, "drm-")) continue;
        std::istringstream fields(line);
        std::string key;
        fields >> key;
        if (key == "drm-client-id:") fields >> client;
        if (key == "drm-pdev:") fields >> pci;
        if (key == "drm-engine-render:") fields >> ns;
        if (key == "drm-resident-system0:") fields >> kib;
      }
      if (ns < 0 || client.empty() || !seen.insert(pci + "/" + client).second) continue;
      render += ns;
      if (kib >= 0) memory = std::max(memory, 0.) + kib / 1024.;
      if (!pci.empty() && gpuMHz < 0) {
        auto base = "/sys/bus/pci/devices/" + pci + "/drm/";
        for (auto &card : std::filesystem::directory_iterator(base, ec)) {
          auto mhz = number(card.path().string() + "/gt/gt0/rps_act_freq_mhz");
          if (mhz >= 0) { gpuMHz = mhz; break; }
        }
      }
    }
    if (!seen.empty() && lastRender >= 0 && render >= lastRender && elapsed > 0)
      gpuLoad = std::min(100., (render - lastRender) / (elapsed * 1e7));
    lastRender = seen.empty() ? -1 : render;
  }

  void update(double now) {
    if (!front.showStats) {
      last = fps = lastTotal = 0;
      lastRender = -1;
      frames = 0;
      return;
    }
    double elapsed = now - last;
    if (last) {
      ++frames;
      if (elapsed < .5) return;
    }
    double used = cpuSeconds();
    if (last) {
      fps = frames / elapsed;
      usage = std::clamp(100. * (used - lastCPU) / (elapsed * cores), 0., 100.);
    }
    sampleCPU();
    sampleGPU(last ? elapsed : 0);
    frames = 0;
    last = now;
    lastCPU = used;
  }

  static std::string value(double v, const char *format) {
    return v >= 0 ? fmt(format, v) : "--";
  }

  void draw(int w, int h) const {
    if (!front.showStats) return;
    ink.begin(0, w, h);
    const float x = ink.W * .5f - 251;
    ink.box(x, 8, 502, 78, 7, Ink::C(Ink::NIGHT, .91f));
    const vec4 gold = Ink::C(Ink::CAB), paper = Ink::C(Ink::PAPER);
    ink.text(FN_TAPE, 15, x+12, 22, gold, fps ? fmt("%.1f FPS", fps) : "-- FPS");
    ink.text(FN_TAPE, 12, x+178, 22, paper, fmt("%dx%d", R.W, R.H), 1);
    ink.text(FN_TAPE, 12, x+262, 22, gold, "CLOCK", 1);
    ink.text(FN_TAPE, 12, x+340, 22, gold, "GAME LOAD", 1);
    ink.text(FN_TAPE, 12, x+490, 22, gold, "F3  HIDE", 1);
    auto row = [&](int y, const char *label, std::string name, double mhz, double load,
                   const std::string &a, const std::string &b) {
      ink.text(FN_TAPE, 13, x+12, y, gold, label);
      if (ink.width(FN_BODY, 13, name) > 140) {
        while (!name.empty() && ink.width(FN_BODY, 13, name+"...") > 140) name.pop_back();
        name += "...";
      }
      ink.text(FN_BODY, 13, x+44, y, paper, name);
      ink.text(FN_TAPE, 13, x+262, y, paper, value(mhz, "%.0f MHz"), 1);
      ink.text(FN_TAPE, 13, x+340, y, paper, value(load, "%.1f%%"), 1);
      ink.text(FN_TAPE, 12, x+418, y, paper, a, 1);
      ink.text(FN_TAPE, 12, x+490, y, paper, b, 1);
    };
    row(46, "CPU", cpu, cpuMHz, fps ? usage : -1, value(cpuLoad,"ALL %.0f%%"), value(temp,"%.0f C"));
    row(68, "GPU", gpu, gpuMHz, gpuLoad, value(memory,"%.0f MiB"), value(R.gpuMs > 0 ? R.gpuMs : -1,"%.1f ms"));
    ink.flush();
  }
};
