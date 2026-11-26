# SPDX-FileCopyrightInfo: Copyright © DUNE Project contributors, see file LICENSE.md in module root
# SPDX-License-Identifier: LicenseRef-GPL-2.0-only-with-DUNE-exception

import logging
from dune.packagemetadata import getCMakeFlags

logger = logging.getLogger(__name__)
cmakeFlags = getCMakeFlags()

withMPI = bool(cmakeFlags.get('HAVE_MPI', False))

if withMPI:
    # If mpi4py is available, import it first: it initializes MPI according
    # to its configuration (mpi4py.rc) and loads the MPI library.
    # Without mpi4py the compiled module initializes MPI itself (with
    # MPI_THREAD_MULTIPLE). Only the conversion from and to mpi4py
    # communicators needs mpi4py.
    try:
        from mpi4py import MPI
        if MPI.COMM_WORLD.Get_rank() >= 0:
            logger.debug('MPI initialized successfully using mpi4py')
    except ImportError:
        logger.debug('mpi4py not found, MPI is initialized by dune-common')
else:
    logger.debug('dune not configured with mpi')

# The communication objects are defined in the compiled module. They are
# available from here to match the C++ header layout and, for compatibility,
# also from `dune.common`.
from ._common import Communication, No_Comm, comm
