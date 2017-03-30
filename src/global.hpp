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
