/**
 * MIT License
 *
 * Copyright (c) 2017 Parsiad Azimzadeh
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#ifndef MLINTERP_HPP
#define MLINTERP_HPP

#include <cassert>
#include <cstddef>
#include <limits>

namespace mlinterp {

struct natord {
  template <typename Index, Index Dimension>
  static Index mux(const Index *nd, const Index *indices) {
    Index index = 0, product = 1, i = Dimension - 1;
    while (true) {
      index += indices[i] * product;
      if (i == 0) {
        break;
      }
      product *= nd[i--];
    }
    return index;
  }
};

struct rnatord {
  template <typename Index, Index Dimension>
  static Index mux(const Index *nd, const Index *indices) {
    Index index = 0, product = 1, i = 0;
    while (true) {
      index += indices[i] * product;
      if (i == Dimension - 1) {
        break;
      }
      product *= nd[i++];
    }
    return index;
  }
};

namespace {

template <typename T, typename...> struct helper {
  template <typename Index> void run(const Index *, Index, Index *, T *) {}
};

template <typename T, typename T1, typename T2, typename... Args>
struct helper<T, T1, T2, Args...> : helper<T, Args...> {
  const T *xd;
  const T *xi;
  std::size_t prev_mid;

  helper(T1 xd, T2 xi, Args... args)
      : helper<T, Args...>(args...), xd(xd), xi(xi), prev_mid(0) {}

  template <typename Index>
  void run(const Index *nd, Index n, Index *indices, T *weights) {
    // Must have at least one point per axis
    assert(*nd > 0);

    const T x = xi[n];
    const Index nd0 = *nd;

    Index mid;
    T weight;

    if (nd0 == 1 || x <= xd[0]) {
      // Data point is less than left boundary
      mid = 0;
      weight = T(1);
    } else if (x >= xd[nd0 - 1]) {
      // Data point is greater than right boundary
      mid = nd0 - 2;
      weight = T(0);
    } else {
      const Index hint = static_cast<Index>(prev_mid);
      if (hint < nd0 - 1 && xd[hint] <= x && x < xd[hint + 1]) {
        mid = hint;
      } else if (hint < nd0 - 2 && xd[hint + 1] <= x && x < xd[hint + 2]) {
        mid = hint + 1;
      } else {
        // Branchless binary search for tick with xd[mid] <= x < xd[mid + 1]
        Index lo = 0;
        Index len = nd0 - 1;
        while (len > 1) {
          const Index half = len >> 1;
          const Index rem = len - half;
          const std::size_t mask =
              std::size_t(0) - static_cast<std::size_t>(xd[lo + rem] <= x);
          lo += static_cast<Index>(static_cast<std::size_t>(half) & mask);
          len = rem;
        }
        mid = lo;
      }
      prev_mid = static_cast<std::size_t>(mid);
      weight = (xd[mid + 1] - x) / (xd[mid + 1] - xd[mid]);
    }

    *indices = mid;
    *weights = weight;

    helper<T, Args...> &base = (*this);
    base.run(nd + 1, n, indices + 1, weights + 1);
  }
};

template <typename Order> struct order_strides {
  static constexpr bool is_strided = false;
};

template <> struct order_strides<natord> {
  static constexpr bool is_strided = true;
  template <typename Index, Index Dimension>
  static void compute(const Index *nd, Index *strides) {
    Index product = 1;
    Index i = Dimension - 1;
    while (true) {
      strides[i] = product;
      if (i == 0) {
        break;
      }
      product *= nd[i--];
    }
  }
};

template <> struct order_strides<rnatord> {
  static constexpr bool is_strided = true;
  template <typename Index, Index Dimension>
  static void compute(const Index *nd, Index *strides) {
    Index product = 1;
    Index i = 0;
    while (true) {
      strides[i] = product;
      if (i == Dimension - 1) {
        break;
      }
      product *= nd[i++];
    }
  }
};

template <typename T, typename Index, std::size_t Dimension, bool IsStrided>
struct eval_point {
  template <typename Order>
  static T eval(const Index *nd, const Index *, const T *yd,
                const Index *indices, const T *weights, T eps) {
    constexpr std::size_t Power = std::size_t(1) << Dimension;
    Index buffer[Dimension];
    T acc = T(0);
    for (std::size_t bitstr = 0; bitstr < Power; ++bitstr) {
      T factor = T(1);
      for (std::size_t i = 0; i < Dimension; ++i) {
        if (bitstr & (std::size_t(1) << i)) {
          buffer[i] = indices[i];
          factor *= weights[i];
        } else {
          buffer[i] = indices[i] + 1;
          factor *= T(1) - weights[i];
        }
      }
      if (factor > eps) {
        const Index k =
            Order::template mux<Index, static_cast<Index>(Dimension)>(nd,
                                                                      buffer);
        acc += factor * yd[k];
      }
    }
    return acc;
  }
};

template <typename T, typename Index, std::size_t Dimension>
struct eval_point<T, Index, Dimension, true> {
  template <typename Order>
  static T eval(const Index *, const Index *strides, const T *yd,
                const Index *indices, const T *weights, T eps) {
    constexpr std::size_t Power = std::size_t(1) << Dimension;
    Index base = 0;
    T one_minus_w[Dimension];
    for (std::size_t i = 0; i < Dimension; ++i) {
      base += indices[i] * strides[i];
      one_minus_w[i] = T(1) - weights[i];
    }
    T acc = T(0);
    for (std::size_t bitstr = 0; bitstr < Power; ++bitstr) {
      T factor = T(1);
      for (std::size_t i = 0; i < Dimension; ++i) {
        if (bitstr & (std::size_t(1) << i)) {
          factor *= weights[i];
        } else {
          factor *= one_minus_w[i];
        }
      }
      if (factor > eps) {
        Index k = base;
        for (std::size_t i = 0; i < Dimension; ++i) {
          if (!(bitstr & (std::size_t(1) << i))) {
            k += strides[i];
          }
        }
        acc += factor * yd[k];
      }
    }
    return acc;
  }
};

template <typename T, typename Index> struct eval_point<T, Index, 1, true> {
  template <typename Order>
  static T eval(const Index *, const Index *, const T *yd, const Index *indices,
                const T *weights, T eps) {
    const Index base = indices[0];
    const T w0 = weights[0];
    const T mw0 = T(1) - w0;
    T acc = T(0);
    if (mw0 > eps) {
      acc += mw0 * yd[base + 1];
    }
    if (w0 > eps) {
      acc += w0 * yd[base];
    }
    return acc;
  }
};

template <typename T, typename Index> struct eval_point<T, Index, 2, true> {
  template <typename Order>
  static T eval(const Index *, const Index *strides, const T *yd,
                const Index *indices, const T *weights, T eps) {
    const Index s0 = strides[0];
    const Index s1 = strides[1];
    const Index base = indices[0] * s0 + indices[1] * s1;
    const T w0 = weights[0];
    const T w1 = weights[1];
    const T mw0 = T(1) - w0;
    const T mw1 = T(1) - w1;
    T acc = T(0);
    const T f0 = mw0 * mw1;
    if (f0 > eps) {
      acc += f0 * yd[base + s0 + s1];
    }
    const T f1 = w0 * mw1;
    if (f1 > eps) {
      acc += f1 * yd[base + s1];
    }
    const T f2 = mw0 * w1;
    if (f2 > eps) {
      acc += f2 * yd[base + s0];
    }
    const T f3 = w0 * w1;
    if (f3 > eps) {
      acc += f3 * yd[base];
    }
    return acc;
  }
};

template <typename T, typename Index> struct eval_point<T, Index, 3, true> {
  template <typename Order>
  static T eval(const Index *, const Index *strides, const T *yd,
                const Index *indices, const T *weights, T eps) {
    const Index s0 = strides[0];
    const Index s1 = strides[1];
    const Index s2 = strides[2];
    const Index base = indices[0] * s0 + indices[1] * s1 + indices[2] * s2;
    const T w0 = weights[0];
    const T w1 = weights[1];
    const T w2 = weights[2];
    const T mw0 = T(1) - w0;
    const T mw1 = T(1) - w1;
    const T mw2 = T(1) - w2;
    const T p00 = mw0 * mw1;
    const T p10 = w0 * mw1;
    const T p01 = mw0 * w1;
    const T p11 = w0 * w1;
    T acc = T(0);
    const T f0 = p00 * mw2;
    if (f0 > eps) {
      acc += f0 * yd[base + s0 + s1 + s2];
    }
    const T f1 = p10 * mw2;
    if (f1 > eps) {
      acc += f1 * yd[base + s1 + s2];
    }
    const T f2 = p01 * mw2;
    if (f2 > eps) {
      acc += f2 * yd[base + s0 + s2];
    }
    const T f3 = p11 * mw2;
    if (f3 > eps) {
      acc += f3 * yd[base + s2];
    }
    const T f4 = p00 * w2;
    if (f4 > eps) {
      acc += f4 * yd[base + s0 + s1];
    }
    const T f5 = p10 * w2;
    if (f5 > eps) {
      acc += f5 * yd[base + s1];
    }
    const T f6 = p01 * w2;
    if (f6 > eps) {
      acc += f6 * yd[base + s0];
    }
    const T f7 = p11 * w2;
    if (f7 > eps) {
      acc += f7 * yd[base];
    }
    return acc;
  }
};

template <typename Order, bool IsStrided> struct stride_init {
  template <typename Index, Index Dimension>
  static void run(const Index *, Index *) {}
};

template <typename Order> struct stride_init<Order, true> {
  template <typename Index, Index Dimension>
  static void run(const Index *nd, Index *strides) {
    order_strides<Order>::template compute<Index, Dimension>(nd, strides);
  }
};

} // namespace

template <typename Order = natord, typename... Args, typename T, typename Index>
static void interp(const Index *nd, Index ni, const T *yd, T *yi,
                   Args... args) {
  // Cannot have a negative number of points
  assert(ni >= 0);
  if (ni == 0) {
    return;
  }

  // Infer dimension from arguments
  static_assert(sizeof...(Args) % 2 == 0, "needs 4+2*Dimension arguments");
  constexpr std::size_t Dimension = sizeof...(Args) / 2;
  constexpr bool IsStrided = order_strides<Order>::is_strided;

  // Unpack arguments
  helper<T, Args...> h(args...);

  // Precompute axis strides once for built-in strided orders
  Index strides[Dimension];
  stride_init<Order, IsStrided>::template run<Index,
                                              static_cast<Index>(Dimension)>(
      nd, strides);
  const T eps = std::numeric_limits<T>::epsilon();

  // Perform interpolation for each point
  Index indices[Dimension];
  T weights[Dimension];
  for (Index n = 0; n < ni; ++n) {
    h.run(nd, n, indices, weights);
    yi[n] = eval_point<T, Index, Dimension, IsStrided>::template eval<Order>(
        nd, strides, yd, indices, weights, eps);
  }
}

} // namespace mlinterp

#endif
