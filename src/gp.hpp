#include "bridge.hpp"
#include "log.hpp"

namespace gp {
  template <class T>
  struct rng_base {
    T default_value;
    rng_base(T def);
    virtual T next();
  };

  struct rng_real : rng_base<double> {
    std::default_random_engine generator;
    std::uniform_real_distribution<double> distribution;
    rng_real(unsigned int seed);
    double next();
  };

  struct rng_int_norm : rng_base<int> {
    std::default_random_engine generator;
    std::normal_distribution<double> distribution;
    rng_int_norm(unsigned int seed, double mean, double sd);
    int next();
  };

  const int BASE_BITS = 4; // base is 4bit type

  struct biological_parameters {
    static rng_base<double> static_ratio_generator;
    static rng_base<int> static_int_generator;

    rng_base<double> *ratio_generator = &static_ratio_generator;
    rng_base<int> *deletion_range_generator = &static_int_generator;
    rng_base<int> *duplication_range_generator = &static_int_generator;
    rng_base<int> *duplication_repeatcount_generator = &static_int_generator;
    rng_base<int> *inversion_range_generator = &static_int_generator;
    rng_base<int> *crossover_range_generator = &static_int_generator;

    double mutation_ratio_per_base = .0;
    double deletion_ratio_per_base = .0;
    double duplication_ratio_per_base = .0;
    double inversion_ratio_per_base = .0;

    double single_crossover_ratio_per_base = .0;
    double double_crossover_ratio_per_base = .0;

    double coupling_rates_per_generation = .0;
    double selection_rates_per_generation = .0;
  };

  enum mutation_type : int {
    MUTATION_TYPE_BITSWAP = 0,
    MUTATION_TYPE_DELETION,
    MUTATION_TYPE_DUPLICATION,
    MUTATION_TYPE_INVERSION,
    MUTATION_TYPE_SINGLE_CROSSOVER,
    MUTATION_TYPE_DOUBLE_CROSSOVER,
    NUM_MUTATION_TYPE
  };

  struct mutation_record : gplog::record {
    mutation_type type;
    double pos;
    int range;
    int repeat_count;
    mutation_record(mutation_type type,
                    double pos,
                    int range,
                    int repeat_count);
    void dump(std::ostream &s) const;
    record *clone() const;
  };

  class chromosome {
  private:
    chromosome_type data;
    logger mutation_records;

  public:
    chromosome(int size, base_type initial_value);
    chromosome(const chromosome &original);
    const chromosome_type &raw() const;
    double pos(int index) const;
    int bits() const;
    int size() const;
    const logger &get_history() const;
    void dump(std::ostream &s) const;
    void dump_history(std::ostream &s, char delim) const;
    chromosome *clone(const biological_parameters &params) const;
    void start_recording(bool stop_if_false);
    chromosome_type export_array() const;

    // https://en.wikipedia.org/wiki/Mutation
    // not implement insertion for now
    void mutate_bitflip(double pos);
    void mutate_inversion(double start, int length);
    void mutate_deletion(double start, int length);
    void mutate_duplication(double start, int length, int repeat_count);
    void mutate_single_crossover(double pos,
                                 chromosome &other,
                                 double other_pos);
    void mutate_double_crossover(double pos,
                                 int range,
                                 chromosome &other,
                                 double other_pos,
                                 int other_range);
  };

  class cell {
  private:
    static int id_generator;
    int id;
    int generation;
    std::vector<chromosome*> chromos;
    bool is_recording;
    double fitness;

    cell(); // exclusively used in clone()
    cell *clone(const biological_parameters &params) const;

  public:
    cell(std::vector<int> chromo_struct);
    cell(const cell &original);
    virtual ~cell();
    void dump(std::ostream &s) const;
    void dump_history(std::ostream &s) const;
    void start_recording(bool stop_if_false);
    double get_fitness() const;
    int get_id() const;

    genome_type genome() const;
    void spawn(const cell &mate,
               const biological_parameters &params,
               cell *&child1,
               cell *&child2) const;
    double update_fitness();
  };

  class pool {
  private:
    std::vector<cell*> cells;
    biological_parameters bp;
    bool is_recording;
    cell *champion;

    void natural_selection();
    void update_champion(const cell &new_born);

  public:
    pool(int n, const std::vector<int> &protobiont);
    virtual ~pool();
    void dump(std::ostream &s) const;
    void dump_history(std::ostream &s) const;
    void verify_fitness() const;
    biological_parameters &params();
    void start_recording(bool stop_if_false);
    void next_generation();

    const std::vector<cell*> &get_cells() const;
    const cell &get_best() const;
  };
}
