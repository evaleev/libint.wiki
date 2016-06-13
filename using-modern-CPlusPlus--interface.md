=============================================================================
# intro

libint library provides 2 types of interfaces:

1. low-level, i.e. intended for use from any native language, including Fortran77. This is intended for experts who want to integrate libint library's advanced features (like vectorization) and/or want to squeeze the last drop of performance from libint.
2. high-level based on "modern C++" (C++11 or higher); this API is intended for use by everyone except the few obsessed souls. It is still very efficient, but some optimizations are simply not possible due to the tension between performance and easy-to-use interface. It also does not expose ALL functionality of libint at the moment.

The easiest (and recommended!) way to use libint is via the "modern C++" interface. Even if you are not a C++ programmer, this is the way to go.

This document describes the features of the C++ libint interface. To get a quick feel the interface see:

1. a simple direct closed-shell Hartree-Fock energy code: `tests/hartree-fock/hartree-fock.cc`
2. a more elaborate (shared-memory) parallel closed-shell Hartree-Fock energy code with efficiency comparable to production codes (also includes analytic force and hessian as of version 2.2.0): `tests/hartree-fock/hartree-fock++.cc`

=============================================================================
# prerequisites

1. C++ compiler that supports C++11 standard. C++11 standard is the second most recent C++ international standard for C++, hence most modern compilers support it. You will need to use `-std=c++11` or `-std=c++0x` compiler flag to turn this support on.
2. libint _library_, configured (`./configure ...`), compiled (`make`) and installed (`make install`). To get started you could try [this library](https://github.com/evaleev/libint/releases/download/v2.2.0/libint-2.2.0.tgz) . You will need to specify location of libint headers (`-I/libint_prefix/include`, where `libint_prefix` is the installation prefix specified when you configured libint; by default it's `/usr/local`). You will also need to specify the location of libint library (`-L/libint_prefix/lib`).
3. [Eigen C++ library](eigen.tuxfamily.org/): a headers-only (i.e. no need to compile) linear algebra library. Download, unpack, and pass the location to the compiler (`-I/path/to/eigen/directory`).

=============================================================================
# quick tour of API

to compute integrals you need to

1. include `libint2.hpp` header
2. bootstrap libint (this step initializes some internal data)
3. create a basis set object (potentially, more than one if you are doing, for example, density-fitting)
4. create an integral engine
5. iterate over shell tuples (shell sets), compute integrals, and digest them (store, contract, print, etc.)

## boostrap libint

To bootstrap libint call `initialize()`. When you are done, call `finalize()`. Both of these functions (and other libint-specific classes) live in namespace `libint2`:

```c++
#include <libint2.hpp>

int main(int argc, char* argv[]) {

  libint2::initialize(); // safe to use libint now

  // all other code snippets go here

  libint2::finalize(); // do not use libint after this

  // can repeat the libint2::initialize() ... finalize() cycle as many times as necessary
  
  return 0;
}
```

For brevity I will omit `libint2::` and `std::`: this assumes you added `using namespace libint2;` and `using namespace std;` (NB this is not a good idea to do in global scope in C++ header files).

## create basis set

Here's how to create a basis set object using the built-in basis set library

```c++
string xyzfilename = "/path/to/input_dot_xyz_file"; // see XYZ format description at http://en.wikipedia.org/wiki/XYZ_file_format
ifstream input_file(xyzfilename);
vector<Atom> atoms = read_dotxyz(input_file);

BasisSet obs("cc-pVDZ", atoms);
```

Think of `BasisSet` as a slightly decorated `std::vector<Shell>`. This means that you can manipulate it as a `std::vector` directly, e.g. append shells, reorder shells, sort shells, etc. For example, here's how to sort shells by their angular momenta:

```c++
// need to include standard header <algorithm>

sort(begin(obs), end(obs),
          [](const Shell& a, const Shell& b){
            return a.contr[0].l < b.contr[0].l;
          });
```

NB this example assumes a basis set with segmented or simple general contraction scheme, where each shell has contractions of 1 angular momentum only. Note that the SP shells in
Pople-style basis sets are split to make a segmented basis.

`BasisSet` exists to make basis set construction easier (e.g. by reading standard basis sets from a basis set stash accompanying libint). However C++11's uniform initialization syntax makes it very easy to construct shells and basis sets directly, as shown in `tests/hartree-fock/hartree-fock.cc` .

`BasisSet` uses assumes that all shells of angular momentum > 1 are solid harmonics Gaussians, with few exceptions as denoted in [Gaussian09 manual](http://www.gaussian.com/g_tech/g_ur/m_basis_sets.htm). It is trivial to adjust the type of shells after constructing the basis; the following example shows how to force the use cc-pVTZ basis with Cartesian shells for all d functions:

```c++
BasisSet obs("cc-pVTZ", atoms);
for(auto& shell: obs) {  // NB range-based for
  for(auto& contraction: shell.contr) {
    if (contraction.l == 2) contraction.pure = false;
```

or even simpler:

```c++
BasisSet obs("cc-pVTZ", atoms);
obs.set_pure(false); // use cartesian gaussians
```

## create integral engine

Here's how to create an integral engine for computing overlap integrals:

```C++
Engine s_engine(Operator::overlap,  // will compute overlap ints
                obs.max_nprim(),    // max # of primitives in shells this engine will accept
                obs.max_l()         // max angular momentum of shells this engine will accept
               );
```

The first parameter to the constructor of `Engine` is a value of `enum class Operator` type that specifies the operator (or operator set; see below) that the engine will evaluate. The currently supported values are:

- `Operator::overlap`: overlap;
- `Operator::kinetic`: kinetic energy;
- `Operator::nuclear`: Coulomb potential due to point charges;
- `Operator::emultipole1`: overlap + electric dipole;
- `Operator::emultipole2`: operators in `Operator::emultipole1` + Cartesian electric quadrupole;
- `Operator::emultipole3`: operators in `emultipole2` + Cartesian electric octupole;
- `Operator::delta`: two-body delta function, $\delta(\vec{r}_1 - \vec{r}_2)$;
- `Operator::coulomb`: two-body Coulomb;
- `Operator::cgtg`: contracted Gaussian geminal;
- `Operator::cgtg_times_coulomb`: contracted Gaussian geminal times Coulomb;
- `Operator::delcgtg2`: gradient norm of contracted Gaussian geminal, $| \nabla \dot \mathrm{cgtg}|^2$;

Note that if you want to compute integrals over multiple basis sets, the second and third params (`max_prim` and `max_l`) must be the maximum values of all basis sets that you need to use. These parameters will determine how much memory each engine will reserve.

In this example only 3 parameters are provided to the constructor; these parameters do not have
defaults and can always be specified. Several more parameters can be set to non-default values. The most important is the fourth parameter that specifies the order of geometrical derivatives. Its default value is 0, i.e. the engine will compute non-differentiated integrals by default. The maximum allowed value is 2 (can be increased, if needed: please contact the developer). Other defaulted parameters will be illustrated below.

Making engines for some types of integrals may require additional parameters to define the operator. For example, nuclear attraction integrals (integrals of the Coulomb potential due to the point charges) need to know where the charges are located. This information can be
provided to the constructor, or by using `Engine::set_params()` method:

```C++
// this engine will compute nuclear attraction ints
// by default there are no charges
Engine v_engine(Operator::nuclear,
                obs.max_nprim(), obs.max_l());
v_engine.set_params(make_point_charges(atoms));  // convert `atoms` to point charges
                                                 // classical charges in QM/MM need extra work
```

Another example are electric (Cartesian) multipole integrals. The default is to use the origin, (0,0,0), to define the multipole expansion. If a different point is to be used for the multipole expansion its Cartesian coordinates must be provided, as an `array<double,3>`, via `set_params`:

```C++
Engine mu_engine(Operator::emultipole1, // will compute overlap + electric dipole moments
                 obs.max_nprim(), obs.max_l());
mu_engine.set_params(array<double,3>{2.0, 3.0, 4.0}); // use x=2,y=3,z=4 as the multipole origin
```

Making engines for _two_-body integrals is equally simple:

```C++
Engine eri_engine(Operator::coulomb, obs.max_nprim(), obs.max_l());
```

Several other kernel types are supported, all of these appear in explicitly correlated methods. For example, to compute integrals over a contracted Gaussian-Type Geminals (cGTG), _f(r12) = 0.1 exp(-0.2 r12) - 0.3 exp(-0.4 r12) + 0.5 exp(-0.6 r12)_, use this code:
```C++
vector<pair<double,double>> cgtg_params{{0.2,0.1}, {0.4,-0.3}, {0.6, 0.5}};
Engine cgtg_engine(Operator::cgtg, obs.max_nprim(), obs.max_l());
cgtg_engine.set_params(cgtg_params);
// an alternative is to provide operator params to ctor directly
// but all ctor arguments preceeding params must be given explicitly:
// Engine cgtg_engine(Operator::cgtg, obs.max_nprim(), obs.max_l(),
//                    0,   // regular ints, i.e. not derivs
//                    numeric_limits<double>::epsilon(),  // precision
//                    cgtg_params);
```

Other kernel types derived from cGTG are used similarly:
```C++
Engine cgtg_coulomb_engine(obs.max_nprim(), obs.max_l());
cgtg_coulomb_engine.set_params(cgtg_params);
```

## compute integrals

Using the engines to compute integrals is trivial. Here's how to compute the entire set of
overlap integrals:

```C++

auto shell2bf = obs.shell2bf(); // maps shell index to basis function index
                                // shell2bf[0] = index of the first basis function in shell 0
                                // shell2bf[1] = index of the first basis function in shell 1
                                // ...
auto buf_vec = s_engine.results(); // will point to computed shell sets

for(auto s1=0; s1!=obs.size(); ++s1) {
  for(auto s2=0; s2!=obs.size(); ++s2) {

    cout << "compute shell set {" << s1 << "," << s2 << "} ... ";
    s_engine.compute(obs[s1], obs[s2]);
    cout << "done" << endl;
    auto ints_shellset = buf_vec[0];  // location of the computed integrals
    if (ints_shellset == nullptr)
    continue;  // nullptr returned if the entire shell-set was screened out

    auto bf1 = shell2bf[s1];  // first basis function in first shell
    auto n1 = obs[s1].size(); // number of basis functions in first shell
    auto bf2 = shell2bf[s2];  // first basis function in second shell
    auto n2 = obs[s2].size(); // number of basis functions in second shell

    // integrals are packed into ints_shellset in row-major (C) form
    // this iterates over integrals in this order
    for(auto f1=0; f1!=n1; ++f1)
      for(auto f2=0; f2!=n2; ++f2)
        cout << "  " << bf1+f1 << " " << bf2+f2 << " " << ints_shellset[f1*n2+f2] << endl;
  }
}
```

Each call to `Engine::compute` returns a shell-block of integrals, packed into a linear array. Computing one-shell-block-at-a-time is done for the sake of efficiency.

What about dipole integrals, for example? Calling `compute` method on `mu_engine` will return multiple (namely, _four_) shell blocks, one block per corresponding operator in the integral
set computed by that engine. The 4 shell blocks correspond to (in order) overlap, x-dipole, y-dipole, and z-dipole operators. Here's a code snippet that shows how to digest the integrals:
```C++
for(auto s1=0; s1!=obs.size(); ++s1) {
  for(auto s2=0; s2!=obs.size(); ++s2) {

    cout << "compute shell set {" << s1 << "," << s2 << "} ... ";
    mu_engine.compute(obs[s1], obs[s2]);
    cout << "done" << endl;

    auto bf1 = shell2bf[s1];  // first basis function in first shell
    auto n1 = obs[s1].size(); // number of basis functions in first shell
    auto bf2 = shell2bf[s2];  // first basis function in second shell
    auto n2 = obs[s2].size(); // number of basis functions in second shell

    auto s_shellset = buf_vec[0];     // skipped nullptr check for simplicity
    auto mu_x_shellset = buf_vec[1];
    auto mu_y_shellset = buf_vec[2];
    auot mu_z_shellset = buf_vec[3];
    cout << "e.g. z dipole integrals:" << endl;
    for(auto f1=0; f1!=n1; ++f1)
      for(auto f2=0; f2!=n2; ++f2)
        cout << "  " << bf1+f1 << " " << bf2+f2 << " " << mu_z_shellset[f1*n2+f2] << endl;
  }
}
```
Computing shell-sets of multiple related operators together is again done for the sake of efficiency.

Similarly, an engine constructed with `Operator::emultipole2` will return _10_ shell blocks at a time. The first 4 are the same as in the `emultipole1` case, followed by the 6 Cartesian quadrupole integrals: xx, xy, xz, yy, yz, and zz.

## thread-safety

Integral engines are not thread-safe, i.e. their non-const member functions, such as `compute()` cannot be simultaneously executed from multiple threads. Therefore the user should create one engine per each thread. This topic is outside the scope of this guide. Refer to `tests/hartree-fock/hartree-fock++.cc` for the examples of how to write parallel code using the libint C++ interface.