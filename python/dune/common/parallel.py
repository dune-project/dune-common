# SPDX-FileCopyrightInfo: Copyright © DUNE Project contributors, see file LICENSE.md in module root
# SPDX-License-Identifier: LicenseRef-GPL-2.0-only-with-DUNE-exception

import logging
import textwrap
from dune.packagemetadata import getCMakeFlags

logger = logging.getLogger(__name__)
cmakeFlags = getCMakeFlags()

withMPI = bool(cmakeFlags.get('HAVE_MPI', False))

if withMPI:
    try:
        from mpi4py import MPI
        if MPI.COMM_WORLD.Get_rank() >= 0:
            logger.debug('MPI initialized successfully using mpi4py')
    except ImportError:
        logger.debug('mpi4py not found but MPI used during configuration of dune-common')
        raise RuntimeError(textwrap.dedent("""
            The Dune modules were configured using MPI. For the Python bindings to work,
            the Python package 'mpi4py' is required.
            Please run
                pip install mpi4py
            before rerunning your Dune script.
        """))
else:
    logger.debug('dune not configured with mpi')

# The communication objects are defined in the compiled module. They are
# available from here to match the C++ header layout and, for compatibility,
# also from `dune.common`.
from ._common import Communication, No_Comm, comm
