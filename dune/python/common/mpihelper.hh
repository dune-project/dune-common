// -*- tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*-
// vi: set et ts=4 sw=2 sts=2:
// SPDX-FileCopyrightInfo: Copyright © DUNE Project contributors, see file LICENSE.md in module root
// SPDX-License-Identifier: LicenseRef-GPL-2.0-only-with-DUNE-exception
#ifndef DUNE_PYTHON_COMMON_MPIHELPER_HH
#define DUNE_PYTHON_COMMON_MPIHELPER_HH
#include <type_traits>
#include <vector>

#include <dune/common/parallel/communication.hh>
#include <dune/common/parallel/mpicommunication.hh>
#include <dune/common/parallel/mpihelper.hh>

#include <dune/python/common/typeregistry.hh>
#include <pybind11/operators.h>
#include <pybind11/pybind11.h>

#if HAVE_MPI
namespace Dune::Python::Impl
{
  //! \brief Wrapper around MPI_Comm so pybind11 can attach a dedicated type_caster
  //! without colliding with underlying typedefs (e.g., int in MPICH or void* in OpenMPI).
  struct MPI_Comm_Wrapper
  {
    MPI_Comm_Wrapper() = default;
    MPI_Comm_Wrapper(MPI_Comm value) : value(value) {}
    operator MPI_Comm () const { return value; }
    MPI_Comm value = MPI_COMM_NULL;
  };

  //! \brief Retrieve mpi4py.MPI.Comm at runtime without any compile-time dependency on mpi4py.
  //!
  //! If importIfMissing is false, only checks sys.modules so type_caster::load does not
  //! trigger imports when checking unrelated Python objects.
  inline pybind11::object getMpi4pyCommType(bool importIfMissing = false)
  {
    PyObject* modules = PyImport_GetModuleDict(); // borrowed reference
    PyObject* mpiMod = modules ? PyDict_GetItemString(modules, "mpi4py.MPI") : nullptr;
    if (mpiMod)
      return pybind11::reinterpret_borrow<pybind11::object>(mpiMod).attr("Comm");
    if (importIfMissing)
      return pybind11::module_::import("mpi4py.MPI").attr("Comm");
    return pybind11::none();
  }
} // namespace Dune::Python::Impl

PYBIND11_NAMESPACE_BEGIN(PYBIND11_NAMESPACE)
PYBIND11_NAMESPACE_BEGIN(detail)

  //! \brief Runtime-only pybind11 type_caster bridging mpi4py.MPI.Comm and MPI_Comm
  //! via standard MPI_Comm_f2c / MPI_Comm_c2f and mpi4py's public py2f() / f2py() API.
  template <>
  struct type_caster<Dune::Python::Impl::MPI_Comm_Wrapper>
  {
  public:
    PYBIND11_TYPE_CASTER(
      Dune::Python::Impl::MPI_Comm_Wrapper,
      const_name("mpi4py.MPI.Comm")
    );

    // Python (mpi4py.MPI.Comm) -> C++ (MPI_Comm_Wrapper)
    bool load(handle src, bool)
    {
      if (!src || src.is_none())
        return false;
      try
      {
        auto commType = Dune::Python::Impl::getMpi4pyCommType(/*importIfMissing=*/false);
        if (commType.is_none() || !pybind11::isinstance(src, commType))
          return false;
        MPI_Fint fcomm = src.attr("py2f")().cast<MPI_Fint>();
        value.value = MPI_Comm_f2c(fcomm);
        return !PyErr_Occurred();
      }
      catch (const pybind11::error_already_set&)
      {
        return false;
      }
    }

    // C++ (MPI_Comm_Wrapper) -> Python (mpi4py.MPI.Comm)
    static handle cast(const Dune::Python::Impl::MPI_Comm_Wrapper& comm,
                       return_value_policy /* policy */,
                       handle /* parent */)
    {
      auto commType = Dune::Python::Impl::getMpi4pyCommType(/*importIfMissing=*/true);
      MPI_Fint fcomm = MPI_Comm_c2f(comm.value);
      return commType.attr("f2py")(fcomm).release();
    }
  };

PYBIND11_NAMESPACE_END(detail)
PYBIND11_NAMESPACE_END(PYBIND11_NAMESPACE)
#endif // HAVE_MPI

namespace Dune::Python
{

  // registerCommunication
  // -------------------------------

  template< class Comm, class... objects >
  inline static void registerCommunication ( pybind11::class_< Comm, objects... > cls )
  {
    using pybind11::operator""_a;

    cls.def( pybind11::init<>() );
    cls.def( pybind11::init< const Comm& >() );
    cls.def( pybind11::init( []( No_Comm comm ) { return Comm( comm ); } ) );

#if HAVE_MPI
    if constexpr ( std::is_same_v< Comm, Dune::Communication< MPI_Comm > > )
    {
      cls.def( pybind11::init( []( Impl::MPI_Comm_Wrapper comm ) {
        return Comm( static_cast< MPI_Comm >( comm ) );
      } ) );
    }
#endif

    cls.def_property_readonly( "rank", &Comm::rank );
    cls.def_property_readonly( "size", &Comm::size );

    cls.def( pybind11::self == pybind11::self );
    cls.def( pybind11::self != pybind11::self );

    cls.def( "barrier", &Comm::barrier );

    cls.def( "min", [] ( const Comm &self, double x ) { return self.min( x ); }, "x"_a );
    cls.def( "min", [] ( const Comm &self, std::vector< double > x ) { self.min( x.data(), x.size() ); return x; }, "x"_a );

    cls.def( "max", [] ( const Comm &self, double x ) { return self.max( x ); }, "x"_a );
    cls.def( "max", [] ( const Comm &self, std::vector<double> x ) { self.max( x.data(), x.size() ); return x; }, "x"_a );

    cls.def( "sum", [] ( const Comm &self, double x ) { return self.sum( x ); }, "x"_a );
    cls.def( "sum", [] ( const Comm &self, std::vector<double> x ) { self.sum( x.data(), x.size() ); return x; }, "x"_a );

    cls.def( "broadcast", [] ( const Comm &self, double x, int root ) { self.broadcast( &x, 1, root); return x; }, "x"_a, "root"_a );
    cls.def( "broadcast", [] ( const Comm &self, std::vector<double> x, int root ) { self.broadcast( x.data(), x.size(), root); return x; }, "x"_a, "root"_a );

    cls.def( "gather", [] ( const Comm &self, double x, int root )
        {
          // result will contain valid values only on rank=root
          std::vector< double > out;
          if( self.rank() == root )
            out.resize( self.size(), x );
          self.gather( &x, out.data(), 1, root);
          return out;
        }, "x"_a, "root"_a );
    cls.def( "scatter", [] ( const Comm &self, double x, int root )
        {
          double out = x;
          self.scatter( &x, &out, 1, root);
          return out;
        }, "x"_a, "root"_a );
  }

  //! \brief Make sure that MPI is initialized, as mpi4py would do it.
  /**
   * If MPI is already initialized, e.g., because mpi4py was imported first,
   * nothing is done. Otherwise MPI is initialized with MPI_THREAD_MULTIPLE,
   * which is the default of mpi4py, and MPI_Finalize is registered via
   * Py_AtExit() (matching mpi4py) so it runs after Python/pybind11 objects
   * are destroyed, but before C++ static / shared-library teardown.
   *
   * Dune::MPIHelper does not finalize MPI that it did not initialize itself
   * and initializes with MPI_THREAD_SINGLE. Call this function before the
   * first call to Dune::MPIHelper::instance(). Without MPI it does nothing.
   */
  inline static void initializeMPI ()
  {
#if HAVE_MPI
    int initialized = 0;
    MPI_Initialized( &initialized );
    if( initialized )
      return;

    int provided = MPI_THREAD_SINGLE;
    MPI_Init_thread( nullptr, nullptr, MPI_THREAD_MULTIPLE, &provided );

    Py_AtExit( []
        {
          int finalized = 0;
          MPI_Finalized( &finalized );
          if( !finalized )
            MPI_Finalize();
        } );
#endif
  }

  inline static void registerCommunication ( pybind11::handle scope )
  {
    using Comm = Dune::Communication< Dune::MPIHelper::MPICommunicator >;

    auto noCommTypeName = GenerateTypeName( "Dune::No_Comm" );
    auto noCommIncludes = IncludeFiles{ "dune/common/parallel/communication.hh" };
    auto [ noCommCls, noCommNotRegistered ] = insertClass< No_Comm >( scope, "No_Comm_Type", noCommTypeName, noCommIncludes );
    if( noCommNotRegistered )
    {
      noCommCls.def( pybind11::init<>() );
      noCommCls.def( pybind11::self == pybind11::self );
      noCommCls.def( pybind11::self != pybind11::self );
      // calling the exported No_Comm object returns the object itself, so that
      // it can be used like a singleton: No_Comm() is No_Comm
      noCommCls.def( "__call__", []( pybind11::object self ) { return self; } );
    }

    auto typeName = GenerateTypeName( "Dune::Communication", "Dune::MPIHelper::MPICommunicator" );
    auto includes = IncludeFiles{ "dune/common/parallel/communication.hh", "dune/common/parallel/mpihelper.hh" };
    auto [ cls, notRegistered ] = insertClass< Comm >( scope, "Communication", typeName, includes );
    if( notRegistered )
    {
      registerCommunication( cls );
#if HAVE_MPI
      pybind11::implicitly_convertible< Impl::MPI_Comm_Wrapper, Comm >();
#endif
      pybind11::implicitly_convertible< No_Comm, Comm >();
    }

    scope.attr( "comm" ) = pybind11::cast( Dune::MPIHelper::getCommunication() );
    scope.attr( "No_Comm" ) = pybind11::cast( Dune::No_Comm{} );
  }

} // namespace Dune::Python

#endif // #ifndef DUNE_PYTHON_COMMON_MPIHELPER_HH
