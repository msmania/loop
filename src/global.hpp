void combination2(unsigned int num_items,
                  double d,
                  int &a,
                  int &b);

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

template <class T, T def>
T safe_pop(typename std::vector<T>::iterator &it,
           const std::vector<T> &v) {
  return (it < v.end()) ? *(it++) : def;
}

bool split(const std::string &line,
           char c,
           std::string &a,
           std::string &b);

void extract_keyvalues(std::istream &s,
  const std::function<void(const std::string &,
                           const std::string &)> &callback);
