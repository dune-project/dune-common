# SPDX-FileCopyrightInfo: Copyright © DUNE Project contributors, see file LICENSE.md in module root
# SPDX-License-Identifier: LicenseRef-GPL-2.0-only-with-DUNE-exception

from io import StringIO
from numpy import array

import os
# enable DUNE_SAVE_BUILD to test various output options
os.environ['DUNE_LOG_LEVEL'] = 'info'
os.environ['DUNE_SAVE_BUILD'] = 'console'

classACode="""
struct MyClassA {
  MyClassA(int a,int b) : a_(a), b_(b) {}
  double b() { return b_; }
  int a_,b_;
};
"""
classBCode="""
#include <iostream>
#include <cmath>
#include <numeric>
#include <dune/python/common/numpyvector.hh>
template <class T> struct MyClassB {
  // the following fails to work correctly
  // MyClassB(T &t, int p, const Dune::Python::NumPyVector<double> &b)
  // - with 'const NumPyVector<double> b_;':  call to deleter ctor
  // - with 'const NumPyVector<double> &b_;': segfaults (this is expected
  //        since array_t->NumPyArray in the __init__ function is explicit and
  //        leads to dangling reference)
  // The following has to be used:
  MyClassB(T &t, int p, pybind11::array_t< double >& b)
  : a_(std::pow(t.a_,p)), b_(b) {}
  double b() { return std::accumulate(b_.begin(),b_.end(),0.); }
  int a_;
  const Dune::Python::NumPyVector<double> b_;
};
"""
runCode="""
#include <iostream>
template <class T> int run(T &t) {
  return t.a_ * t.b();
}
"""

runVec="""
#include <dune/python/common/numpyvector.hh>
template <class T>
void run(pybind11::array_t< T >& a)
{
  Dune::Python::NumPyVector< T > x( a );
  for( size_t i=0; i<x.size(); ++i )
    x[ i ] += i;
}
"""

def test_numpyvector():
    """
    Test correct exchange of numpy arrays to C++ side.
    """
    from dune.generator.algorithm import run
    x = array([0.]*100)
    run("run",StringIO(runVec),x)
    for i in range(len(x)):
        assert x[i] == float(i)

def test_class_export():
    from dune.generator.importclass import load
    from dune.generator.algorithm   import run
    from dune.typeregistry import generateTypeName
    a = 2.
    x = array([2.]*10)
    cls = load("MyClassA",StringIO(classACode),10,20)
    assert run("run",StringIO(runCode),cls) == 10*20
    clsName, _ = generateTypeName("MyClassB",cls)
    cls = load(clsName,StringIO(classBCode),cls,2,x)
    assert run("run",StringIO(runCode),cls) == 10**2*10*a
    x[:] = array([3.]*10)[:]
    assert run("run",StringIO(runCode),cls) == 10**2*10*3
    # the following does not work
    x = array([4.]*10)
    # the 'B' class still keeps the old vector 'x' alive
    assert run("run",StringIO(runCode),cls) == 10**2*10*3

commCheckCode="""
#include <dune/common/parallel/communication.hh>
#include <dune/common/parallel/mpihelper.hh>
int getCommSize(Dune::Communication<Dune::MPIHelper::MPICommunicator> c) {
  return c.size();
}
"""

def test_communicator():
    """
    Test mapping between Dune::Communication and mpi4py.MPI.Comm
    """
    import dune.common
    from dune.common import Communication, No_Comm, comm
    from dune.generator.algorithm import load as loadAlgorithm

    # Test JIT-compiled C++ function taking Dune::Communication by value
    # (verifies implicit conversion works across translation units without mpi4py headers!)
    getCommSize = loadAlgorithm("getCommSize", StringIO(commCheckCode), comm)

    if dune.common.parallel.withMPI:
        from mpi4py import MPI
        c1 = Communication(MPI.COMM_WORLD)
        c2 = Communication(c1)
        c3 = Communication(dune.common.comm)
        c4 = Communication(MPI.COMM_SELF)
        c5 = Communication(No_Comm)
        assert c1 == c2
        assert c1 == c3
        assert c1 != c4
        assert c4 == c5
        assert c1 == MPI.COMM_WORLD
        assert MPI.COMM_WORLD == c1
        assert c1 != MPI.COMM_SELF
        assert c4 == MPI.COMM_SELF
        assert c4 == No_Comm
        assert c1 != None
        assert c1.rank == MPI.COMM_WORLD.rank
        assert c1.size == MPI.COMM_WORLD.size
        assert c4.rank == 0
        assert c4.size == 1

        # Custom split communicator
        split = MPI.COMM_WORLD.Split(color=MPI.COMM_WORLD.rank % 2, key=MPI.COMM_WORLD.rank)
        try:
            cs = Communication(split)
            assert cs == split
            assert cs.rank == split.rank
            assert cs.size == split.size
            # Implicit conversion into JIT-compiled C++ function
            assert getCommSize(MPI.COMM_WORLD) == MPI.COMM_WORLD.size
            assert getCommSize(MPI.COMM_SELF) == 1
            assert getCommSize(split) == split.size
            assert getCommSize(No_Comm) == 1
        finally:
            split.Free()
    else:
        c = Communication(dune.common.comm)
        assert c == comm
        assert c == No_Comm
        assert No_Comm == c
        assert c != None
        assert c.rank == 0
        assert c.size == 1
        assert getCommSize(comm) == 1
        assert getCommSize(No_Comm) == 1

if __name__ == "__main__":
    from dune.packagemetadata import getDunePyDir
    _ = getDunePyDir()
    test_class_export()
    test_numpyvector()
    test_communicator()
