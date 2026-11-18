#pragma once
#include "boundary_mesh.hpp"
#include "leash_world.hpp"
#include <d3d9.h>

namespace ftools {
bool boundaryWorldContext(IDirect3DDevice9*,LeashProjection&,const D3DMATRIX&);
bool drawWorldBoundary(IDirect3DDevice9*,BoundaryMesh&,const LeashProjection&,const BoundaryStyle&,bool requireDepth=true);
// Internal native-host callbacks; these are not part of the exported host ABI.
bool worldBoundaryWanted() noexcept;
bool renderNativeWorldBoundary(IDirect3DDevice9*,const D3DMATRIX&) noexcept;
}
