
namespace gp {
  class rng {
  private:

  public:
    virtual double next();
  };

  class rng_manual : public rng {
  private:
    double default_value;

  public:
    rng_manual(double def);
    void set_default(double new_value);
    virtual double next();
  };

  class rng_normal : public rng {
  private:
    std::default_random_engine generator;
    std::uniform_real_distribution<double> distribution;

  public:
    rng_normal();
    virtual double next();
  };

  class chromosome {
  private:
    std::vector<char> data;

  public:
    chromosome(int size, char initial_value);
    const std::vector<char> &raw() const;

    // https://en.wikipedia.org/wiki/Mutation
    void mutate_bitflip(double pos);
    void mutate_inversion(double start, double end);
    void mutate_deletion(double start, double end);
    void mutate_duplication(double start, double end, int repeat_count);

    void dump(std::ostream &s);
  };

  class life {
  private:
    std::vector<chromosome*> chromos;

  public:
    life(std::vector<int> structure, char initial_value);
    virtual ~life();
    void dump(std::ostream &s);
  };

  class pool {
  private:
    std::vector<life*> lives;
    const rng &creator;

  public:
    pool(rng &creator, int n);
    virtual ~pool();
    void dump(std::ostream &s);
  };
}
