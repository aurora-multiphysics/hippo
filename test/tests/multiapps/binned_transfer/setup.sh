#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")"

source_case=../../vectorpostprocessors/binned_average_value/foam

# Copy only prescribed inputs. The source case may already have been run or decomposed.
rm -rf foam
rm -f main_transferred_*.csv
mkdir -p foam/{0,constant,system}
cp "$source_case"/0/{T,U,p,p_rgh,rho} foam/0/
cp "$source_case"/constant/{g,momentumTransport,physicalProperties} foam/constant/
cp "$source_case"/system/{blockMeshDict,controlDict,decomposeParDict,fvSchemes,fvSolution} foam/system/
blockMesh -case foam
