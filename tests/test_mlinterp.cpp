#include <cmath>
#include <gtest/gtest.h>
#include <mlinterp>

using namespace mlinterp;

TEST(test_mlinterp, test_1d) {
  constexpr double b = 3.14159265358979323846, a = -b;

  constexpr int nxd = 100, nd[] = {nxd};
  double xd[nxd];
  double yd[nxd];
  for (int n = 0; n < nxd; ++n) {
    xd[n] = a + (b - a) / (nxd - 1) * n;
    yd[n] = sin(xd[n]);
  }

  constexpr int ni = 1000;
  double xi[ni];
  for (int n = 0; n < ni; ++n) {
    xi[n] = a + (b - a) / (ni - 1) * n;
  }

  double yi[ni];
  interp(nd, ni, yd, yi, xd, xi);

  for (int n = 0; n < ni; ++n) {
    EXPECT_NEAR(yi[n], sin(xi[n]), 0.001);
  }
}

TEST(test_mlinterp, test_2d) {
  constexpr double b = 3.14159265358979323846, a = -b;

  constexpr int nxd = 200, nyd = 150, nd[] = {nxd, nyd};
  double xd[nxd];
  for (int i = 0; i < nxd; ++i) {
    xd[i] = a + (b - a) / (nxd - 1) * i;
  }
  double yd[nyd];
  for (int j = 0; j < nyd; ++j) {
    yd[j] = a + (b - a) / (nyd - 1) * j;
  }
  double *zd = new double[nxd * nyd];
  for (int i = 0; i < nxd; ++i) {
    for (int j = 0; j < nyd; ++j) {
      const int n = j + i * nyd;
      zd[n] = sin(xd[i]) * cos(yd[j]);
    }
  }

  constexpr int m = 1000, ni = m * m;
  double *xi = new double[ni];
  double *yi = new double[ni];
  for (int i = 0; i < m; ++i) {
    for (int j = 0; j < m; ++j) {
      const int n = j + i * m;
      xi[n] = a + (b - a) / (m - 1) * i;
      yi[n] = a + (b - a) / (m - 1) * j;
    }
  }

  double *zi = new double[ni];
  interp(nd, ni, zd, zi, xd, xi, yd, yi);

  for (int n = 0; n < ni; ++n) {
    EXPECT_NEAR(zi[n], sin(xi[n]) * cos(yi[n]), 0.001);
  }

  delete[] zd;
  delete[] xi;
  delete[] yi;
  delete[] zi;
}

TEST(test_mlinterp, test_4d_degenerate_axes_origin) {
  const int nd_nat[] = {1, 1, 30000, 40000};
  double xd0[] = {0.0};
  double xd1[] = {0.0};
  double *xd2 = new double[30000];
  double *xd3 = new double[40000];
  for (int i = 0; i < 30000; ++i) {
    xd2[i] = static_cast<double>(i);
  }
  for (int i = 0; i < 40000; ++i) {
    xd3[i] = static_cast<double>(i);
  }

  double yd[] = {42.0};
  double xi[] = {0.0};
  double yi[] = {0.0};

  interp(nd_nat, 1, yd, yi, xd0, xi, xd1, xi, xd2, xi, xd3, xi);
  EXPECT_DOUBLE_EQ(yi[0], 42.0);

  const int nd_rnat[] = {30000, 40000, 1, 1};
  yi[0] = 0.0;
  interp<rnatord>(nd_rnat, 1, yd, yi, xd2, xi, xd3, xi, xd0, xi, xd1, xi);
  EXPECT_DOUBLE_EQ(yi[0], 42.0);

  delete[] xd2;
  delete[] xd3;
}
