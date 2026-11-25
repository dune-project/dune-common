# SPDX-FileCopyrightInfo: Copyright © DUNE Project contributors, see file LICENSE.md in module root
# SPDX-License-Identifier: LicenseRef-GPL-2.0-only-with-DUNE-exception

"""
Tests for the Python interface of Dune::Communication.

The tests are run sequentially and with several MPI ranks. They only use
the public Python API (dune.common.parallel, dune.common) so that they are
independent of how the conversion from/to mpi4py communicators is
implemented.
"""

import sys

import dune.common
from dune.common import Communication, No_Comm, comm
import dune.common.parallel as parallel


def test_default_communicator():
    # dune.common.parallel provides the same objects as dune.common
    assert parallel.comm is comm
    assert parallel.Communication is Communication
    assert parallel.No_Comm is No_Comm
    assert dune.common.comm is comm
    if parallel.withMPI:
        from mpi4py import MPI
        assert comm.rank == MPI.COMM_WORLD.rank
        assert comm.size == MPI.COMM_WORLD.size
    else:
        assert comm.rank == 0
        assert comm.size == 1


def test_no_comm():
    # No_Comm behaves like a singleton, calling it returns the same object
    assert No_Comm() is No_Comm
    assert No_Comm == No_Comm
    assert not (No_Comm != No_Comm)
    # No_Comm is interpreted as MPI_COMM_SELF
    c = Communication(No_Comm)
    assert c.rank == 0
    assert c.size == 1
    assert c.sum(3.0) == 3.0
    c.barrier()


def test_reductions_world():
    c = Communication(comm)
    n = c.size
    r = c.rank
    assert c.sum(1.0) == float(n)
    assert c.min(float(r)) == 0.0
    assert c.max(float(r)) == float(n - 1)
    assert c.sum([1.0, float(r)]) == [float(n), float(n * (n - 1) / 2)]
    assert c.broadcast(float(r) + 1.0, 0) == 1.0
    assert c.broadcast([float(r), 2.0], n - 1) == [float(n - 1), 2.0]
    g = c.gather(float(r), 0)
    if r == 0:
        assert g == [float(i) for i in range(n)]
    c.barrier()


def test_mpi4py_conversion():
    if not parallel.withMPI:
        return
    from mpi4py import MPI
    world = MPI.COMM_WORLD
    selfc = MPI.COMM_SELF

    c1 = Communication(world)
    c2 = Communication(c1)       # copy
    c3 = Communication(comm)
    c4 = Communication(selfc)
    assert c1 == c2
    assert c1 == c3
    assert c4.rank == 0 and c4.size == 1
    assert c1 == world
    assert c4 == selfc
    assert c1 != selfc
    assert c1.rank == world.rank
    assert c1.size == world.size


def test_duplicated_communicator():
    if not parallel.withMPI:
        return
    from mpi4py import MPI
    dup = MPI.COMM_WORLD.Dup()
    try:
        c = Communication(dup)
        # a duplicate is a different communicator with the same group
        assert c == dup
        assert c != Communication(comm)
        assert c.rank == dup.rank
        assert c.size == dup.size
        assert c.sum(1.0) == float(dup.size)
    finally:
        dup.Free()


def test_split_communicator():
    if not parallel.withMPI:
        return
    from mpi4py import MPI
    world = MPI.COMM_WORLD
    color = world.rank % 2
    sub = world.Split(color, world.rank)
    try:
        c = Communication(sub)
        expected = len([r for r in range(world.size) if r % 2 == color])
        assert c.size == expected
        assert c.rank == world.rank // 2
        # reduction only involves the ranks of the sub-communicator
        assert c.sum(1.0) == float(expected)
        assert c.max(float(world.rank)) == float(max(r for r in range(world.size) if r % 2 == color))
        c.barrier()
    finally:
        sub.Free()


if __name__ == "__main__":
    test_default_communicator()
    test_no_comm()
    test_reductions_world()
    test_mpi4py_conversion()
    test_duplicated_communicator()
    test_split_communicator()
