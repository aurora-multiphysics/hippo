#pragma once

#include "GeneralUserObject.h"

#include <optional>
#include <string>

/// Static geometry of a region divided into streamwise bins.
class FoamBinningBase : public GeneralUserObject
{
public:
  static InputParameters validParams();

  FoamBinningBase(const InputParameters & params);

  void initialize() final {}
  void execute() final {}
  void finalize() final {}

  /// Number of bins in this region.
  unsigned int numBins() const { return _nbins; }

  /// Return the zero-based local bin index, or std::nullopt outside the region.
  virtual std::optional<unsigned int> bin(const Point & point) const = 0;

  /// Return the streamwise unit vector at a point in the region.
  virtual RealVectorValue direction(const Point & point) const = 0;

  /// Return the geometric centre of the given local bin.
  virtual Point binCenter(unsigned int bin) const = 0;

  /// Return the streamwise length of the given local bin in mesh coordinate units.
  virtual Real binLength(unsigned int bin) const = 0;

protected:
  RealVectorValue unitVectorParam(const std::string & name) const;
  void checkBin(unsigned int bin) const;

  static constexpr Real tolerance = 1e-12; // Absolute distance in mesh coordinate units.
  const unsigned int _nbins;
};
