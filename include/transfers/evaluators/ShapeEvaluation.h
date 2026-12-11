#pragma once

#include "FoamParallelTypes.h"
#include "pTraits.H"
#include "timpi/standard_type.h"

template <typename T>
struct ShapeEvaluation
{
  /// Sum of the field values from the containing elements.
  T sum = Foam::pTraits<T>::zero;
  /// Number of elements contributing to the sum.
  unsigned int count = 0;
};

namespace TIMPI
{

/// Give pull_parallel_vector_data an MPI datatype for the element sum and count.
template <typename T>
class StandardType<ShapeEvaluation<T>> : public DataType
{
public:
  static constexpr bool is_fixed_type = true;

  explicit StandardType([[maybe_unused]] const ShapeEvaluation<T> * example = nullptr)
  {
#ifdef TIMPI_HAVE_MPI
    const ShapeEvaluation<T> temporary;
    const auto & evaluation = example ? *example : temporary;

    StandardType<T> value_type(&evaluation.sum);
    StandardType<unsigned int> count_type;

    MPI_Aint base;
    MPI_Aint offsets[2];
    timpi_call_mpi(MPI_Get_address(&evaluation, &base));
    timpi_call_mpi(MPI_Get_address(&evaluation.sum, &offsets[0]));
    timpi_call_mpi(MPI_Get_address(&evaluation.count, &offsets[1]));

    for (auto & offset : offsets)
      offset -= base;

    int lengths[2] = {1, 1};
    MPI_Datatype types[2] = {value_type, count_type};
    MPI_Datatype prototype;
    timpi_call_mpi(MPI_Type_create_struct(2, lengths, offsets, types, &prototype));
    timpi_call_mpi(MPI_Type_create_resized(prototype, 0, sizeof(ShapeEvaluation<T>), &_datatype));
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
