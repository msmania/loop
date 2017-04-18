#include <map>
#include <list>
#include <random>
#include <functional>
#include <assert.h>
#include <dlfcn.h>
#include "gp.hpp"

void gp::cell::update_fitness(double (*calculate_fitness)(const genome_type&)) {
  fitness = calculate_fitness ? calculate_fitness(genome()) : .0;
}

void gp::pool::load_plugin() {
  if (!plugin_handle && !calculate_fitness) {
    auto plugin = dlopen(config.plugin_path.c_str(), RTLD_LAZY);
    if (plugin) {
      auto f = dlsym(plugin, config.plugin_entrypoint.c_str());
      if (f) {
        plugin_handle = plugin;
        calculate_fitness = reinterpret_cast<double (*)(const genome_type&)>(f);
        return;
      }
      dlclose(plugin);
    }
  }
}

void gp::pool::unload_plugin() {
  assert(cells.size() == 0);
  if (plugin_handle) {
    calculate_fitness = nullptr;
    dlclose(plugin_handle);
    plugin_handle = nullptr;
  }
}
