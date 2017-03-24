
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

  typedef unsigned char base_type;
  const int BASE_BITS = 4; // base is 4bit type

  struct biological_parameters {
    static rng_base<double> static_ratio_generator;
    static rng_base<int> static_int_generator;

    rng_base<double> *position_generator = &static_ratio_generator;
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
  };

  class chromosome {
  private:
    std::vector<base_type> data;

    chromosome(); // exclusively used in clone()

  public:
    chromosome(int size, base_type initial_value);
    const std::vector<base_type> &raw() const;
    double pos(int index) const;
    int bits() const;
    int size() const;
    void dump(std::ostream &s);
    chromosome *clone(const biological_parameters &params) const;

    // https://en.wikipedia.org/wiki/Mutation
    // not implement insertion for now
    void mutate_bitflip(double pos);
    void mutate_inversion(double start, unsigned int length);
    void mutate_deletion(double start, unsigned int length);
    void mutate_duplication(double start, unsigned int length, int repeat_count);
    void mutate_single_crossover(double pos,
                                 chromosome &other,
                                 double other_pos);
    void mutate_double_crossover(double pos,
                                 unsigned int range,
                                 chromosome &other,
                                 double other_pos,
                                 unsigned int other_range);
  };

  class life {
  private:
    std::vector<chromosome*> chromos;

    life(); // exclusively used in clone()
    life *clone(const biological_parameters &params) const;

  public:
    life(std::vector<int> chromo_struct);
    virtual ~life();
    void dump(std::ostream &s);

    int spawn(const life &mate,
              const biological_parameters &params,
              life *&child1,
              life *&child2) const;
  };
/*
  class pool {
  private:
    std::vector<life*> lives;
    const rng &creator;

  public:
    pool(rng &creator, int n);
    virtual ~pool();
    void dump(std::ostream &s);
  };
*/
}
