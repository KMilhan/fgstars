Eigen is imported unmodified from the upstream git tag recorded in
`third_party/starstudio-dependencies.json`.

The parent Star Studio CMake project exposes the header-only subtree through a
small `Eigen3::Eigen` interface target so legacy consumers no longer need a
host Eigen CMake package.
