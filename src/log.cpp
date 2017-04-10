#include <iostream>
#include <iomanip>
#include <fstream>
#include <list>
#include <functional>
#include "log.hpp"

gplog::record::~record() {}

gplog::new_generation::new_generation(int idx, int n) : idx(idx), n(n) {}

void gplog::new_generation::dump(std::ostream &s) const {
  s << "generation#" << idx << " (N=" << n << ")";
}

gplog::record *gplog::new_generation::clone() const {
  return new new_generation(*this);
}

gplog::spawn::spawn(int parent1, int parent2, int child1, int child2)
: parent1(parent1),
  parent2(parent2),
  child1(child1),
  child2(child2) {}

gplog::record *gplog::spawn::clone() const {
  return new spawn(*this);
}

void gplog::spawn::dump(std::ostream &s) const {
  s << "spawn (" << parent1 << ", " << parent2
    << ") -> (" << child1 << ", " << child2 << ")";
}

gplog::update_champion::update_champion(int id, int size, double fitness)
  : id(id), size(size), fitness(fitness) {}

gplog::record *gplog::update_champion::clone() const {
  return new update_champion(*this);
}

void gplog::update_champion::dump(std::ostream &s) const {
  s << "new champion (#" << id << '@' << size << ' '
    << std::fixed << std::setw(8) << std::setprecision(6) << fitness << ')';
}

gplog::mutation::mutation(mutation_type type,
                          double pos,
                          int range,
                          int repeat_count)
  : type(type), pos(pos), range(range), repeat_count(repeat_count) {}

void gplog::mutation::dump(std::ostream &s) const {
  s << type
    << ':' << std::fixed << std::setw(8) << std::setprecision(6) << pos
    << ':' << range
    << ':' << repeat_count;
}

gplog::record *gplog::mutation::clone() const {
  return new mutation(*this);
}

gplog::removed::removed(int id, double ratio) : id(id), ratio(ratio) {}

void gplog::removed::dump(std::ostream &s) const {
  s << "removed (id=" << id << ' '
    << std::fixed << std::setw(8) << std::setprecision(6) << ratio << ')';
}

gplog::record *gplog::removed::clone() const {
  return new removed(*this);
}

logger::logger() : callback(nullptr), recording_level(LOG_NONE) {}

std::function<void(gplog::record*)> logger::set_callback(std::function<void(gplog::record*)> new_callback) {
  callback.swap(new_callback);
  return new_callback;
}

void logger::log(log_level level,
                 const std::function<gplog::record*()> &generator) {
  if (level <= recording_level && callback != nullptr) {
    callback(generator());
  }
}
