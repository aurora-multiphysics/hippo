#pragma once

#include "FoamParallelTypes.h"
#include "pTraits.H"
#include "libmesh/id_types.h"
#include "libmesh/libmesh_common.h"
#include "timpi/standard_type.h"

template <typename T>
struct NearestEvaluation
{
  T value = Foam::pTraits<T>::zero;
  libMesh::Real distance_squared = 0.;
  libMesh::dof_id_type entity_id = 0;
};

namespace TIMPI
{

/// Give pull_parallel_vector_data an MPI datatype for the sample value and its ranking data.
template <typename T>
class StandardType<NearestEvaluation<T>> : public DataType
{
public:
  static constexpr bool is_fixed_type = true;

  explicit StandardType([[maybe_unused]] const NearestEvaluation<T> * example = nullptr)
  {
#ifdef TIMPI_HAVE_MPI
    const NearestEvaluation<T> temporary;
    const auto & evaluation = example ? *example : temporary;

    StandardType<T> value_type(&evaluation.value);
    StandardType<libMesh::Real> distance_type;
    StandardType<libMesh::dof_id_type> entity_type;

    MPI_Aint base;
    MPI_Aint offsets[3];
    timpi_call_mpi(MPI_Get_address(&evaluation, &base));
    timpi_call_mpi(MPI_Get_address(&evaluation.value, &offsets[0]));
    timpi_call_mpi(MPI_Get_address(&evaluation.distance_squared, &offsets[1]));
    timpi_call_mpi(MPI_Get_address(&evaluation.entity_id, &offsets[2]));

    for (auto & offset : offsets)
      offset -= base;

    int lengths[3] = {1, 1, 1};
    MPI_Datatype types[3] = {value_type, distance_type, entity_type};
    MPI_Datatype prototype;
    timpi_call_mpi(MPI_Type_create_struct(3, lengths, offsets, types, &prototype));
    timpi_call_mpi(MPI_Type_create_resized(prototype, 0, sizeof(NearestEvaluation<T>), &_datatype));
    this->commit();
    timpi_call_mpi(MPI_Type_free(&prototype));
#endif
  }

  /// Duplicate the MPI datatype so each instance can free its own handle.
  StandardType([[maybe_unused]] const StandardType & other) : DataType()
  {
#ifdef TIMPI_HAVE_MPI
    timpi_call_mpi(MPI_Type_dup(other._datatype, &_datatype));
#endif
  }

  // Assignment must not shallow-copy an owned MPI datatype handle.
  StandardType & operator=(const StandardType &) = delete;

  ~StandardType() { this->free(); }
};

} // namespace TIMPI
