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

void gp::pool::load_plugin(const char *path) {
  if (!plugin_handle && !calculate_fitness) {
    auto plugin = dlopen(path, RTLD_LAZY);
    if (plugin) {
      auto f = reinterpret_cast<double (*)(const genome_type &)>(dlsym(plugin, "get_fitness"));
      if (f) {
        plugin_handle = plugin;
        calculate_fitness = f;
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
