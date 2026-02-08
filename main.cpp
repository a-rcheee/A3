#include <cstdint>
#include <functional>
#include <iostream>
#include <random>
#include <string>
#include <vector>
#include <unordered_set>

struct HashFuncGen {
  uint32_t a;
  uint32_t b;
  HashFuncGen(uint32_t seed = 1) {
    std::mt19937 rng(seed);
    a = rng();
    b = rng();
  }
  uint32_t operator()(const std::string& s) const {
    uint32_t x = (uint32_t)std::hash<std::string>{}(s);
    return a * x + b;
  }
};

class RandomStreamGen {
  const std::string chars = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";
  std::mt19937 rng;
  std::vector<std::string> stream;

public:
  RandomStreamGen(int total, uint32_t seed = 1) : rng(seed) {
    for (int i = 0; i < total; ++i) {
      stream.push_back(nextString());
    }
  }

  std::string nextString() {
    int len = (int)(rng() % 30) + 1;
    std::string s;
    for (int i = 0; i < len; ++i) {
      int idx = (int)(rng() % chars.size());
      s.push_back(chars[idx]);
    }
    return s;
  }

  std::vector<std::string> getPrefix(int percent) const {
    if (percent < 0) {
      percent = 0;
    }
    if (percent > 100) {
      percent = 100;
    }
    int k = (int)(stream.size() * (percent / 100.0));
    std::vector<std::string> pref;
    for (int i = 0; i < k; ++i) {
      pref.push_back(stream[i]);
    }
    return pref;
  }

  std::vector<std::string> getBatch(int pos, int count) const {
    int n = (int)stream.size();
    if (pos < 0) {
      pos = 0;
    }
    if (pos > n) {
      pos = n;
    }
    int end = pos + count;
    if (end > n) {
      end = n;
    }
    std::vector<std::string> batch;
    for (int i = pos; i < end; ++i) {
      batch.push_back(stream[i]);
    }
    return batch;
  }

  int size() const {
    return (int)stream.size();
  }
};

void Test(const std::vector<std::string>& data, const HashFuncGen& h, int buckets = 16) {
  std::vector<int> cnt(buckets, 0);
  for (const auto& s : data) {
    cnt[h(s) % buckets]++;
  }

  int mn = cnt[0];
  int mx = cnt[0];
  for (int x : cnt) {
    if (x < mn) {
      mn = x;
    }
    if (x > mx) {
      mx = x;
    }
  }

  std::cout << "buckets =" << buckets << " min =" << mn << " max =" << mx << " avg =" << (double)data.size() / buckets << "\n";
}

class HyperLogLog {
  int B;
  int m;
  std::vector<unsigned char> reg;

  int rho32(uint32_t x) const {
    if (x == 0) {
      return 32;
    }
    int z = 0;
    while ((x % 2) == 0) {
      z++;
      x /= 2;
    }
    return z;
  }

  double alpha() const {
    return 0.7213 / (1.0 + 1.079 / m);
  }

public:
  HyperLogLog(int B_) : B(B_) {
    m = 1 << B;
    reg.assign(m, 0);
  }

  void add(uint32_t h) {
    uint32_t idx = h >> (32 - B);
    uint32_t w = h << B;
    int rho = rho32(w) + 1;
    int maxRho = (32 - B) + 1;
    if (rho > maxRho) {
      rho = maxRho;
    }

    if (rho > reg[idx]) {
      reg[idx] = (unsigned char)rho;
    }
  }

  double estimate() const {
    double sum = 0.0;
    for (int i = 0; i < m; ++i) {
      sum += std::pow(2.0, -(int)reg[i]);
    }
    return alpha() * m * m / sum;
  }
};


int main() {
  int streamSize = 25;
  int step = 5;

  RandomStreamGen gen(streamSize, 123);
  HashFuncGen hasher(111);

  Test(gen.getPrefix(100), hasher, 16);

  std::cout << "\n Split  \n";
  int percents[] = {25, 50, 75, 100};
  for (int p : percents) {
    auto pref = gen.getPrefix(p);
    std::cout << "t=" << p << "% size " << pref.size() << ":\n";
    for (const auto& s : pref) {
      std::cout << "  " << s << " -> hash " << hasher(s) << "\n";
    }
    std::cout << "\n";
  }

  std::cout << "\n Split  \n";
  for (int pos = 0, t = 1; pos < gen.size(); pos += step, ++t) {
    auto batch = gen.getBatch(pos, step);
    std::cout << "t=" << t << " get " << batch.size() << " string\n";
    for (const auto& s : batch) {
      std::cout << "  " << s << " -> hash " << hasher(s) << "\n";
    }
    std::cout << "\n";
  }

  std::cout << "\n HyperLogLog  \n";
  int B = 12;
  int bigStreamSize = 100000;
  int bigStep = 5000;
  RandomStreamGen gen2(123);
  HyperLogLog hll(B);
  std::unordered_set<std::string> exact;
  int t2 = 0;
  for (int i = 1; i <= bigStreamSize; ++i) {
    std::string x = gen2.nextString();
    exact.insert(x);
    hll.add(hasher(x));
    if (i % bigStep == 0 || i == bigStreamSize) {
      t2++;
      std::cout << t2 << " " << i << " " << exact.size() << " " << hll.estimate() << "\n";
    }
  }
  return 0;
}
