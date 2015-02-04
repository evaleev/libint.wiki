=============================================================================
# intro

libint library provides 2 types of interfaces:
1. low-level, i.e. intended for use from any native language, including Fortran77. This is intended for experts who want to integrate libint library deeply ... it is the only way to get the highest possible performance with libint!
2. high-level based on "modern C++" (C++11 or higher); this API is intended for non-expert use. It is still very efficient, but some optimization are simply not possible due to the tension between performance and easy-to-use interface.

The easiest way to get started with libint is to use its "modern C++" interface. Even if you are not a C++ programmer, this is the recommended way forward.

This document describes the features of the C++ libint interface. To get a quick feel the interface see:

1. a simple direct closed-shell Hartree-Fock energy code: `tests/hartree-fock/hartree-fock.cc`
2. a more elaborate parallel closed-shell Hartree-Fock energy (with efficiency comparable to production codes): `tests/hartree-fock/hartree-fock++.cc`

=============================================================================
# prerequisites

1. [Eigen C++ library](eigen.tuxfamily.org/): a headers-only (i.e. no need to compile) linear algebra library
2. libint _library_; to get started you could try [this library]()

=============================================================================
# quick tour of API

to compute integrals you need to

1. include `libint2.hpp` header
2. create a basis set object (potentially, more than one if you are doing, for example, density-fitting)
3. create an integral engine
4. iterate over shell tuples (shell sets), compute integrals, and digest them (store, contract, print, etc.)

## create basis set

Here's how to create a basis set object using the built-in basis set library

```c++
#include <libint2.hpp> // from now on will omit this

std::string xyzfilename = "/path/to/input_dot_xyz_file"; // see XYZ format description at http://en.wikipedia.org/wiki/XYZ_file_format
std::ifstream input_file(xyzfilename);
std::vector<libint2::Atom> atoms = read_dotxyz(input_file);

libint2::BasisSet obs("cc-pVDZ", atoms);
```

Think of `libint2::BasisSet` as a slightly decorated `std::vector<libint2::Shell>`. See how to construct a basis set directly in `tests/hartree-fock/hartree-fock.cc` .

## create integral engine

Here's how to create a one-body integral engine for computing overlap integrals:

```C++
// obs was created above

libint2::OneBodyEngine onebody_engine(libint2::OneBodyEngine::overlap, // will compute overlap ints
                                      obs.max_nprim(), // max # of primitives in shells this engine will accept
                                      obs.max_l()      // max angular momentum of shells this engine will accept
                                     );
```

Making engines for other types of one-body integrals may require additional parameters to define the operator. For example, nuclear attraction integrals (integrals of the Coulomb potential due to the point charges) need to know where the charges are located:

```C++
libint2::OneBodyEngine onebody_engine(libint2::OneBodyEngine::nuclear, // will compute nuclear attraction ints
                                      obs.max_nprim(), // max # of primitives in shells this engine will accept
                                      obs.max_l()      // max angular momentum of shells this engine will accept
                                     );
onebody_engine.set_q(atoms); // atoms specifies the charges
```

Making engines for _two_-body integrals is equally simple, except the engine type is now parametrized by
the integral kernel type. For example, two-electron repulsion ints engine:

```C++
typedef libint2::TwoBodyEngine<libint2::Coulomb> coulomb_engine_t;
coulomb_engine_t twobody_engine(obs.max_nprim(), // max # of primitives in shells this engine will accept
                                obs.max_l()      // max angular momentum of shells this engine will accept
                               );
```
