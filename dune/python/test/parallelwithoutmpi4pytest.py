# SPDX-FileCopyrightInfo: Copyright © DUNE Project contributors, see file LICENSE.md in module root
# SPDX-License-Identifier: LicenseRef-GPL-2.0-only-with-DUNE-exception

"""
Test the parallel Python interface if mpi4py is not available when
dune.common is imported. If mpi4py is installed it is hidden at first and
imported afterwards.
"""

import sys

# make mpi4py unavailable: the import raises an ImportError
sys.modules["mpi4py"] = None
sys.modules["mpi4py.MPI"] = None

import dune.common
from dune.common import Communication, No_Comm, comm
import dune.common.parallel as parallel


def test_without_mpi4py():
    assert "mpi4py" not in [m for m, v in sys.modules.items() if v is not None]
    assert comm.size >= 1
    assert 0 <= comm.rank < comm.size
    assert comm.sum(1.0) == float(comm.size)
    assert comm.max(float(comm.rank)) == float(comm.size - 1)
    c = Communication(No_Comm)
    assert c.rank == 0 and c.size == 1
    comm.barrier()


def test_importing_mpi4py_later():
    """
    If MPI was initialized without mpi4py, mpi4py picks up the initialized MPI
    and the communicators can be converted.
    """
    if not parallel.withMPI:
        return
    try:
        import importlib.util
        if importlib.util.find_spec("mpi4py") is None:
            return
    except (ValueError, ImportError):
        return
    del sys.modules["mpi4py"]
    del sys.modules["mpi4py.MPI"]
    from mpi4py import MPI
    assert MPI.Is_initialized()
    # MPI is initialized with the default thread level of mpi4py
    assert MPI.Query_thread() == MPI.THREAD_MULTIPLE
    c = Communication(MPI.COMM_WORLD)
    assert c == comm
    assert c.size == MPI.COMM_WORLD.size
    assert Communication(MPI.COMM_SELF).size == 1


class _FinalizeCheck:
    """Verify MPI is still usable while Python objects are destroyed at exit."""

    def __init__(self, c):
        self._comm = c

    def __del__(self):
        self._comm.barrier()


_finalize_check = _FinalizeCheck(comm)


if __name__ == "__main__":
    test_without_mpi4py()
    test_importing_mpi4py_later()
