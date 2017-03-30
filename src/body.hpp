enum neuron_type : signed char {
  ACTION_MOVE = 0x01,
  ACTION_TURN = 0x02,
  ACTION_SEE = 0x04,
  ACTION_SMELL = 0x5,
  ACTION_AMPLIFY = 0x10,
  ACTION_ATTENUATE = 0x20,
  ACTION_NEAR_JMP_IF_GREATER = 0x40,
  ACTION_NEAR_JMP_IF_LESS = 0x41,
  ACTION_FAR_JMP_IF_GREATER = 0x30,
  ACTION_FAR_JMP_IF_LESS = 0x31,
  ACTION_STOP = -1
};

enum ground_type : signed char {
  GROUND_NONE = ' ',
  GROUND_WALL = '#',
  GROUND_FOOD = '$',
};

template <class T>
void circular_shift(std::vector<T> &v,
                    typename std::vector<T>::iterator &it,
                    int delta) {
  it += delta;
  if (it < v.begin()) {
    it = v.end() - ((v.begin() - it - 1) % v.size() + 1);
  }
  else if (it >= v.end()) {
    it = v.begin() + (it - v.end()) % v.size();
  }
}

struct external_status {
  int x;
  int y;
  int direction;
};

struct internal_status {
  int energy;
  double working_memory;
};

class ground_2d {
private:
  std::vector<ground_type> pixels;
  int width;

public:
  ground_2d(int width, int height);
  const ground_type &get(int x, int y) const;
  ground_type &pixel(int x, int y);
  const std::vector<ground_type> &get_pixels() const;
};

class life;

class field {
private:
  std::map<life*, external_status> lives;
  ground_2d ground;

public:
  field(int width, int height);
  void add(life &life);
  void move(life &life);
  void turn(life &life, neuron_type delta);
  double sense(life &life, ground_type target);

  external_status &get_status(life &life);
  ground_2d &get_ground();
};

typedef std::vector<neuron_type> chromosome_type;

class life {
private:
  field &world;
  std::vector<chromosome_type> brain;
  internal_status status;

  int action(std::vector<chromosome_type>::iterator &chromo,
             std::vector<neuron_type>::iterator &head);
  static void near_jump_helper(bool jump_if_true,
                               std::vector<neuron_type>::iterator &head);
  void far_jump_helper(bool jump_if_true,
                       std::vector<chromosome_type>::iterator &chromo,
                       std::vector<neuron_type>::iterator &head);

public:
  life(field &field,
       int initial_energy,
       const std::vector<chromosome_type> &array);
  int survive(int energy);
  void hit_wall();
  void take_food();

  const internal_status &get_status() const;
  external_status &get_external_status();
  internal_status &get_status();
  void replace_brain(const std::vector<chromosome_type> &new_brain);
};
