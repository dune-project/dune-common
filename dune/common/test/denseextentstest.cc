// -*- tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 2 -*-
// vi: set et ts=4 sw=2 sts=2:
// SPDX-FileCopyrightInfo: Copyright © DUNE Project contributors, see file LICENSE.md in module root
// SPDX-License-Identifier: LicenseRef-GPL-2.0-only-with-DUNE-exception
#include <config.h>

#include <array>
#include <cstddef>
#include <span>
#include <type_traits>
#include <utility>

#include <dune/common/dynmatrix.hh>
#include <dune/common/dynvector.hh>
#include <dune/common/fmatrix.hh>
#include <dune/common/fvector.hh>
#include <dune/common/scalarmatrixview.hh>
#include <dune/common/scalarvectorview.hh>
#include <dune/common/std/extents.hh>
#include <dune/common/test/testsuite.hh>

// Test the mdspan-like index space and the multi-index element access
// of the dense vector and matrix types

using namespace Dune;

template <class V>
void checkDenseVector (TestSuite& testSuite, V& v)
{
  TestSuite subTestSuite("checkDenseVector");

  static_assert(V::rank() == 1);
  static_assert(std::is_same_v<typename V::index_type, typename V::extents_type::index_type>);
  static_assert(std::is_same_v<typename V::rank_type, typename V::extents_type::rank_type>);
  subTestSuite.check(v.extent(0) == v.size());
  subTestSuite.check(v.extents().extent(0) == v.size());
  if constexpr(V::rank_dynamic() == 0)
    subTestSuite.check(V::static_extent(0) == v.size());
  else
    subTestSuite.check(V::static_extent(0) == std::dynamic_extent);

  for (std::size_t i = 0; i < v.size(); ++i) {
    v[std::array{i}] = i;
    subTestSuite.check(v[i] == i);
    std::array<int,1> index{int(i)};
    subTestSuite.check(std::as_const(v)[std::span{index}] == i);
  }

  testSuite.subTest(subTestSuite);
}

template <class M>
void checkDenseMatrix (TestSuite& testSuite, M& m)
{
  TestSuite subTestSuite("checkDenseMatrix");

  static_assert(M::rank() == 2);
  static_assert(std::is_same_v<typename M::index_type, typename M::extents_type::index_type>);
  static_assert(std::is_same_v<typename M::rank_type, typename M::extents_type::rank_type>);
  subTestSuite.check(m.extent(0) == m.N());
  subTestSuite.check(m.extent(1) == m.M());
  subTestSuite.check(m.extents().extent(0) == m.N());
  subTestSuite.check(m.extents().extent(1) == m.M());
  if constexpr(M::rank_dynamic() == 0) {
    subTestSuite.check(M::static_extent(0) == m.N());
    subTestSuite.check(M::static_extent(1) == m.M());
  }

  for (std::size_t i = 0; i < m.N(); ++i) {
    for (std::size_t j = 0; j < m.M(); ++j) {
      m[std::array{i,j}] = 10*i + j;
      subTestSuite.check(m[i][j] == 10*i + j);
      std::array<int,2> indices{int(i),int(j)};
      subTestSuite.check(std::as_const(m)[std::span{indices}] == 10*i + j);
#if __cpp_multidimensional_subscript >= 202110L
      subTestSuite.check(m[i,j] == 10*i + j);
#endif
    }
  }

  testSuite.subTest(subTestSuite);
}


int main ()
{
  TestSuite testSuite;

  // static extents of the dense types
  static_assert(std::is_same_v<FieldVector<double,3>::extents_type, Std::extents<std::size_t,3>>);
  static_assert(std::is_same_v<FieldMatrix<double,2,3>::extents_type, Std::extents<std::size_t,2,3>>);
  static_assert(std::is_same_v<DynamicVector<double>::extents_type, Std::dims<1>>);
  static_assert(std::is_same_v<DynamicMatrix<double>::extents_type, Std::dims<2>>);
  static_assert(FieldMatrix<double,2,3>::static_extent(0) == 2);
  static_assert(FieldMatrix<double,2,3>::static_extent(1) == 3);
  static_assert(FieldMatrix<double,2,3>::rank_dynamic() == 0);
  static_assert(DynamicMatrix<double>::rank_dynamic() == 2);

  { // vectors
    FieldVector<double,3> fv;
    checkDenseVector(testSuite, fv);
    DynamicVector<double> dv(4);
    checkDenseVector(testSuite, dv);
    double s = 0;
    Impl::ScalarVectorView<double> sv(&s);
    checkDenseVector(testSuite, sv);
  }

  { // matrices
    FieldMatrix<double,2,3> fm;
    checkDenseMatrix(testSuite, fm);
    DynamicMatrix<double> dm(3,2);
    checkDenseMatrix(testSuite, dm);
    double s = 0;
    Impl::ScalarMatrixView<double> sm(&s);
    checkDenseMatrix(testSuite, sm);
  }

  { // a DynamicMatrix without rows cannot determine its number of columns
    DynamicMatrix<double> dm;
    testSuite.check(dm.extent(0) == 0);
    testSuite.check(dm.extent(1) == 0);
    testSuite.check(dm.extents() == Std::dims<2>(0,0));
  }

  { // size() keeps its meaning: number of rows of a matrix
    FieldMatrix<double,2,3> fm;
    testSuite.check(fm.size() == 2);
    testSuite.check(fm.extent(0) == 2 && fm.extent(1) == 3);
  }

  return testSuite.exit();
}
