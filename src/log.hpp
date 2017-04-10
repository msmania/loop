enum mutation_type : int {
  MUTATION_TYPE_BITSWAP = 0,
  MUTATION_TYPE_DELETION,
  MUTATION_TYPE_DUPLICATION,
  MUTATION_TYPE_INVERSION,
  MUTATION_TYPE_SINGLE_CROSSOVER,
  MUTATION_TYPE_DOUBLE_CROSSOVER,
  NUM_MUTATION_TYPE
};

enum log_level : int {
  LOG_NONE = -1,
  LOG_IMPORTANT = 0,
  LOG_INFO,
  LOG_DEBUG,
  LOG_NOISE,
};

namespace gplog {
  struct record {
    virtual ~record();
    virtual void dump(std::ostream &s) const = 0;
    virtual record *clone() const = 0;
  };

  struct new_generation : record {
    int idx;
    int n;
    new_generation(int idx, int n);
    void dump(std::ostream &s) const;
    record *clone() const;
  };

  struct spawn : record {
    int parent1;
    int parent2;
    int child1;
    int child2;
    spawn(int parent1, int parent2, int child1, int child2);
    void dump(std::ostream &s) const;
    record *clone() const;
  };

  struct update_champion : record {
    int id;
    int size;
    double fitness;
    update_champion(int id, int size, double fitness);
    void dump(std::ostream &s) const;
    record *clone() const;
  };

  struct mutation : record {
    mutation_type type;
    double pos;
    int range;
    int repeat_count;
    mutation(mutation_type type,
             double pos,
             int range,
             int repeat_count);
    void dump(std::ostream &s) const;
    record *clone() const;
  };

  struct removed : record {
    int id;
    double ratio;
    removed(int id, double ratio);
    void dump(std::ostream &s) const;
    record *clone() const;
  };
}

class logger {
private:
  std::function<void(gplog::record*)> callback;

public:
  log_level recording_level;

  logger();
  std::function<void(gplog::record*)> set_callback(std::function<void(gplog::record*)> new_callback);

  // Use lazy evaluation not to create a record when recording is not active
  void log(log_level level, const std::function<gplog::record*()> &generator);
};
