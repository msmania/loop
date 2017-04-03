enum mutation_type : int {
  MUTATION_TYPE_BITSWAP = 0,
  MUTATION_TYPE_DELETION,
  MUTATION_TYPE_DUPLICATION,
  MUTATION_TYPE_INVERSION,
  MUTATION_TYPE_SINGLE_CROSSOVER,
  MUTATION_TYPE_DOUBLE_CROSSOVER,
  NUM_MUTATION_TYPE
};

namespace gplog {
  struct record {
    virtual ~record();
    virtual void dump(std::ostream &s) const = 0;
    virtual record *clone() const = 0;
  };

  struct new_generation : record {
    int n;
    new_generation(int n);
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
    double fitness;
    update_champion(int id, double fitness);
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
}

class logger {
private:
  std::list<gplog::record*> records;
  bool is_recording;

public:
  logger();
  logger(const logger &original);
  ~logger();

  // Use lazy evaluation not to create a record when recording is not active
  void log(const std::function<gplog::record*()> &generator);

  const unsigned int size() const;
  void start_recording(bool stop_if_false);
  void clear_records();
  void save(const char *filename, const char *prefix_per_line) const;
  void dump(std::ostream &s, const char *prefix_per_line) const;
};

extern logger global_logger;
