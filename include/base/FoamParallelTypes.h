#pragma once

#include "VectorSpace.H"
#include "timpi/standard_type.h"

#include <array>
#include <type_traits>

namespace TIMPI
{

/// TIMPI needs an MPI datatype to send OpenFOAM VectorSpace types such as vectors and tensors.
/// This specialization builds that datatype from the component type.
template <typename T>
class StandardType<
    T,
    std::enable_if_t<
        std::is_base_of_v<Foam::VectorSpace<T, typename T::cmptType, T::nComponents>, T>>>
  : public DataType
{
public:
  static constexpr bool is_fixed_type = true;

  using Component = typename T::cmptType;

  static constexpr std::size_t N = T::nComponents;

  explicit StandardType([[maybe_unused]] const T * example = nullptr)
  {
#ifdef TIMPI_HAVE_MPI
    T temporary;
    const T & value = example ? *example : temporary;

    StandardType<Component> component_type(&value[0]);

    MPI_Aint base;
    std::array<MPI_Aint, N> offsets;
    std::array<int, N> lengths;
    std::array<MPI_Datatype, N> types;

    timpi_call_mpi(MPI_Get_address(&value, &base));

    for (std::size_t i = 0; i < N; ++i)
    {
      timpi_call_mpi(MPI_Get_address(&value[i], &offsets[i]));

      offsets[i] -= base;
      lengths[i] = 1;
      types[i] = component_type;
    }

    MPI_Datatype prototype;

    timpi_call_mpi(
        MPI_Type_create_struct(N, lengths.data(), offsets.data(), types.data(), &prototype));

    timpi_call_mpi(MPI_Type_create_resized(prototype, 0, sizeof(T), &_datatype));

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
