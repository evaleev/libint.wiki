<!-- to typeset equations refer to https://www.codecogs.com/latex/eqneditor.php , copy/paste "URL Encoded" output as the URL -->

***

# intro

This document describes the features of the "modern" C++ libint interface (version 2.6.0). To get a quick feel the interface see:

1. a simple direct closed-shell Hartree-Fock energy code: `tests/hartree-fock/hartree-fock.cc`
2. a more elaborate (shared-memory) parallel code for closed-shell Hartree-Fock energy (+ forces and _core_ hessian (i.e. sans orbital response)) with efficiency comparable to production codes: `tests/hartree-fock/hartree-fock++.cc`

***

# prerequisites

To be able to use the C++11 interface you will need to have the following: 

1. C++ compiler that supports C++11 standard. C++11 standard is the _third_ most recent C++ international standard for C++, hence most modern compilers support it fully. Most compilers will default to C++11 or later, but if yours does not you will need to use `-std=c++11` compiler flag to turn this support on.
2. libint _library_, configured (`cmake ...`) and installed (`cmake --target install...`). To get started you could try [this library](https://github.com/evaleev/libint/releases/download/v2.7.0-beta.3/libint-2.7.0-beta.3.tgz) . In cmake you can just do `find_package(Libint2)`; if compiling a program that depends on libint manually you will need to specify the location of libint headers (`-I/libint_prefix/include`, where `libint_prefix` is the installation prefix specified when you configured libint; by default it's `/usr/local`). You will also need to specify the location of libint library (`-L/libint_prefix/lib`).
3. [Eigen C++ library](eigen.tuxfamily.org/): a headers-only (i.e. no need to compile) linear algebra library. Download, unpack, and pass the location to the compiler (`-I/path/to/eigen/directory`).

***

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
  libint2::initialize();  // safe to use libint now .. do `libint2::initialize(true)` to produce diagnostic messages

  // all other code snippets go here

  libint2::finalize();  // do not use libint after this

  // can repeat the libint2::initialize() ... finalize() cycle as many times as
  // necessary

  return 0;
}
```

For brevity I will omit `libint2::` and `std::`: this assumes you added `using namespace libint2;` and `using namespace std;` (NB this is not a good idea to add these statements in global scope of C++ _header_ files).

## create a basis set

Here's how to create a basis set object using the built-in basis set library

```c++
// #include <fstream>, <string>, and <vector>

string xyzfilename = "/path/to/input_dot_xyz_file"; // see XYZ format description at http://en.wikipedia.org/wiki/XYZ_file_format
ifstream input_file(xyzfilename);
vector<Atom> atoms = read_dotxyz(input_file);

BasisSet obs("cc-pVDZ", atoms);
```

Think of `BasisSet` as a slightly decorated `std::vector<Shell>`. This means that you can manipulate it as a `std::vector` directly, e.g. append shells, reorder shells, sort shells, etc. For example, here's how to sort shells by their angular momenta:

```c++
// #include <algorithm> and <iterator>

// print out the original basis
std::copy(begin(obs), end(obs),
          std::ostream_iterator<Shell>(std::cout, "\n"));

// stable sort preserves the original order where possible
stable_sort(begin(obs), end(obs),
            [](const Shell& a, const Shell& b){
               return a.contr[0].l < b.contr[0].l;
             });

// print out the resorted basis
std::copy(begin(obs), end(obs),
          std::ostream_iterator<Shell>(std::cout, "\n"));
```

NB this example assumes a basis set with segmented or simple general contraction scheme, where each shell has contractions of 1 angular momentum only. Note that the SP shells in
Pople-style basis sets are split to make a segmented basis.

`BasisSet` exists to make basis set construction easier (e.g. by reading standard basis sets from a basis set stash accompanying libint). However C++11's uniform initialization syntax makes it very easy to construct shells and basis sets directly, as shown in `tests/hartree-fock/hartree-fock.cc` .

`BasisSet` assumes that all shells of angular momentum > 1 are solid harmonics Gaussians, with few exceptions as denoted in [Gaussian09 manual](http://www.gaussian.com/g_tech/g_ur/m_basis_sets.htm). It is trivial to adjust the type of shells after constructing the basis; the following example shows how to force the use cc-pVTZ basis with Cartesian shells for all d functions:

```c++
BasisSet obs("cc-pVTZ", atoms);
for(auto& shell: obs)  // NB range-based for
  for(auto& contraction: shell.contr)
    if (contraction.l == 2) contraction.pure = false;
```

or even simpler:

```c++
BasisSet obs("cc-pVTZ", atoms);
obs.set_pure(false); // use cartesian gaussians
```

## create an integral engine

Prior to version 2.2 libint provided separate engine types for 1-body (`OneBodyEngine`) and 2-body (`TwoBodyEngine`) operators. No longer: a single engine type (`Engine`) handles all integrals. Here's how to create an integral engine for computing overlap integrals:

```C++
Engine s_engine(Operator::overlap,  // will compute overlap ints
                obs.max_nprim(),    // max # of primitives in shells this engine will accept
                obs.max_l()         // max angular momentum of shells this engine will accept
               );
```

The first parameter to the constructor of `Engine` is a value of `enum class Operator` type that specifies the operator (actually, a _set_ of one or more operators; see below) that the engine will evaluate. The currently supported values are listed in the following table.

| Operator set               | Description                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    | Parameters (= default)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   |
|----------------------------|----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|--------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------| 
| `Operator::overlap`        | overlap                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                        | none                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     |
| `Operator::kinetic`        | kinetic energy, ![$-\frac{1}{2} \nabla^2$](https://latex.codecogs.com/svg.latex?%5Cinline%20-%5Cfrac%7B1%7D%7B2%7D%20%5Cnabla%5E2)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                             | none                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     |
| `Operator::nuclear`        | (negative) Coulomb potential due to point charges, ![$- \sum\limits_{I=1}^{\text{\# of charges}} Z_I / \|\vec{r} - \vec{R}_I\|$](https://latex.codecogs.com/svg.latex?%5Cinline%20-%20%5Csum%5Climits_%7BI%3D1%7D%5E%7B%5Ctext%7B%5C%23%20of%20charges%7D%7D%20Z_I%20/%20%7C%5Cvec%7Br%7D%20-%20%5Cvec%7BR%7D_I%7C)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                            | `std::vector<std::pair<Real, std::array<Real, 3>>> = {}`, vector of ![$\{Z_I,\vec{R}_I\}$](https://latex.codecogs.com/svg.latex?%5Cinline%20%5C%7BZ_I%2C%5Cvec%7BR%7D_I%5C%7D) pairs                                                                                                                                                                                                                                                                                                                                     |
| `Operator::emultipole1`    | overlap + 3 components, {x, y, z}, of the (Cartesian) electric dipole operator                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 | `std::array<Real, 3> = {0, 0, 0}`, multipole origin                                                                                                                                                                                                                                                                                                                                                                                                                                                                      |
| `Operator::emultipole2`    | operators in `Operator::emultipole1` + 6 components, {xx, xy, xz, yy, yz, zz}, of the Cartesian electric quadrupole operator                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   | same as `Operator::emultipole1`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                          |
| `Operator::emultipole3`    | operators in `emultipole2` + 10 components, {xxx, xxy, xxz, xyy, xyz, xzz, yyy, yyz, yzz, zzz}, of the Cartesian electric octopole operator                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    | same as `Operator::emultipole1`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                          |
| `Operator::q_gau`          | Generalized Gaussian-charge nuclear potential. The core evaluator at each center is a sum of Gaussian primitives: ![$G_m = \sum_i c_i (\alpha_i/(\alpha_i+\rho))^{m+1/2} F_m(T \cdot \alpha_i/(\alpha_i+\rho))$](https://latex.codecogs.com/svg.latex?%5Cinline%20G_m%20%3D%20%5Csum_i%20c_i%20%28%5Calpha_i%2F%28%5Calpha_i%2B%5Crho%29%29%5E%7Bm%2B1%2F2%7D%20F_m%28T%20%5Ccdot%20%5Calpha_i%2F%28%5Calpha_i%2B%5Crho%29%29). Subsumes all nuclear models via the primitives table below. See [arXiv:2603.16989](https://arxiv.org/abs/2603.16989). | `std::tuple<GaussianPotentialCentersData, std::vector<std::pair<Real, std::array<Real, 3>>>> = {{},{}}`, per-center Gaussian primitives + vector of ![$\{Z_I,\vec{R}_I\}$](https://latex.codecogs.com/svg.latex?%5Cinline%20%5C%7BZ_I%2C%5Cvec%7BR%7D_I%5C%7D) pairs. Use `make_q_gau_data()` helpers to construct. |
| `Operator::opVop`          | small-component nuclear potential, ![$\left(\sigma \cdot \hat{\bf p} \right) V \left(\sigma \cdot \hat{\bf p} \right)$](https://latex.codecogs.com/svg.latex?%5Cinline%20%5Cleft%28%5Csigma%20%5Ccdot%20%5Chat%7B%5Cbf%20p%7D%20%5Cright%29%20V%20%5Cleft%28%5Csigma%20%5Ccdot%20%5Chat%7B%5Cbf%20p%7D%20%5Cright%29), in quaternionic representation as 4 components, { ![$\hat{\bf p} \cdot V \hat{\bf p}$](https://latex.codecogs.com/svg.latex?%5Cinline%20%5Chat%7B%5Cbf%20p%7D%20%5Ccdot%20V%20%5Chat%7B%5Cbf%20p%7D) (scalar), ![$(\hat{\bf p} \times V \hat{\bf p})_x$](https://latex.codecogs.com/svg.latex?%5Cinline%20%28%5Chat%7B%5Cbf%20p%7D%20%5Ctimes%20V%20%5Chat%7B%5Cbf%20p%7D%29_x), ![$(\hat{\bf p} \times V \hat{\bf p})_y$](https://latex.codecogs.com/svg.latex?%5Cinline%20%28%5Chat%7B%5Cbf%20p%7D%20%5Ctimes%20V%20%5Chat%7B%5Cbf%20p%7D%29_y), ![$(\hat{\bf p} \times V \hat{\bf p})_z$](https://latex.codecogs.com/svg.latex?%5Cinline%20%28%5Chat%7B%5Cbf%20p%7D%20%5Ctimes%20V%20%5Chat%7B%5Cbf%20p%7D%29_z) }. Component order: `results()[0]` = scalar, `[1]` = x, `[2]` = y, `[3]` = z. | same as `Operator::nuclear`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                              |
| `Operator::op_q_gau_op`    | same as `Operator::opVop` but with the generalized Gaussian potential (same parameterization as `Operator::q_gau`). Component order: `results()[0]` = scalar, `[1]` = x, `[2]` = y, `[3]` = z. See [arXiv:2603.16989](https://arxiv.org/abs/2603.16989). | same as `Operator::q_gau` |
| `Operator::opemuop`        | (σ·p) **r** (σ·p), the dipole analog of `Operator::opVop`: 12 components = 3 dipole directions × 4 folded Pauli components, see [RKB integrals](#relativistic-rkb-integrals) | origin of the dipole, `std::array<double,3>` (= {0,0,0}) |
| `Operator::giao_overlap`   | zero-field derivative of the overlap over London orbitals (GIAOs) with respect to the magnetic field, 3 components (x, y, z); see [magnetic integrals](#magnetic-london-orbital-integrals) | none |
| `Operator::giao_kinetic`   | same as `Operator::giao_overlap`, for the kinetic energy | none |
| `Operator::giao_nuclear`   | same as `Operator::giao_overlap`, for the Coulomb potential due to point charges | same as `Operator::nuclear` |
| `Operator::angular_momentum` | (**r** − **O**) × ∇, i.e. i times the angular momentum about origin **O**, 3 components (x, y, z); see [magnetic integrals](#magnetic-london-orbital-integrals) | the origin **O**, `std::array<double,3>` (= {0,0,0}) |
| `Operator::sphemultipole`  | real spherical electric multipole moments, ![$O_{l,m} \equiv \mathcal{N}^{\text{sign}(m)}_{l,\|m\|}$](https://latex.codecogs.com/svg.latex?%5Cinline%20O_%7Bl%2Cm%7D%20%5Cequiv%20%5Cmathcal%7BN%7D%5E%7B%5Ctext%7Bsign%7D%28m%29%7D_%7Bl%2C%7Cm%7C%7D) where ![$\mathcal{N}^{\pm}_{l,m}$](https://latex.codecogs.com/svg.latex?%5Cinline%20%5Cmathcal%7BN%7D%5E%7B%5Cpm%7D_%7Bl%2Cm%7D) is defined in [J.M. Pérez-Jordá and W. Yang, J Chem Phys 104, 8003 (1996)](http://aip.scitation.org/doi/abs/10.1063/1.468354) . To obtain the traditional real solid harmonics ![$C^m_l$](https://latex.codecogs.com/svg.latex?%5Cinline%20C%5Em_l) and ![$S^m_l$](https://latex.codecogs.com/svg.latex?%5Cinline%20S%5Em_l) defined [here](https://en.wikipedia.org/wiki/Solid_harmonics) multiply these harmonics by  ![$(-1)^m \sqrt{(2 - \delta_{m,0}) (l + \|m\|)! (l - \|m\|)!}$](https://latex.codecogs.com/svg.latex?%5Cinline%20%28-1%29%5Em%20%5Csqrt%7B%282%20-%20%5Cdelta_%7Bm%2C0%7D%29%20%28l%20&plus;%20%7Cm%7C%29%21%20%28l%20-%20%7Cm%7C%29%21%7D) . | same as `Operator::emultipole1`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                          |
| `Operator::coulomb`        | two-body Coulomb, ![$r_{12}^{-1} \equiv \|\vec{r}_1 - \vec{r}_2\|^{-1}$](https://latex.codecogs.com/svg.latex?%5Cinline%20r_%7B12%7D%5E%7B-1%7D%20%5Cequiv%20%7C%5Cvec%7Br%7D_1%20-%20%5Cvec%7Br%7D_2%7C%5E%7B-1%7D)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                           | none                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     |
| `Operator::cgtg`           | contracted Gaussian geminal, ![$f^{\text{cGTG}}_{12} \equiv \sum\limits_{i=1}^{n} c_i \exp(-\alpha_i r_{12}^2)$](https://latex.codecogs.com/svg.latex?%5Cinline%20f%5E%7B%5Ctext%7BcGTG%7D%7D_%7B12%7D%20%5Cequiv%20%5Csum%5Climits_%7Bi%3D1%7D%5E%7Bn%7D%20c_i%20%5Cexp%28-%5Calpha_i%20r_%7B12%7D%5E2%29)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    | `std::vector<std::pair<Real, Real>> = {}`, vector of ![$\{c_i, \alpha_i\}$](https://latex.codecogs.com/svg.latex?%5Cinline%20%5C%7Bc_i%2C%20%5Calpha_i%5C%7D) pairs                                                                                                                                                                                                                                                                                                                                                      |
| `Operator::cgtg_x_coulomb` | contracted Gaussian geminal times Coulomb, ![$f^{\text{cGTG}}_{12}/r_{12}$](https://latex.codecogs.com/svg.latex?%5Cinline%20f%5E%7B%5Ctext%7BcGTG%7D%7D_%7B12%7D/r_%7B12%7D)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                  | same as `Operator::cgtg`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 |
| `Operator::delcgtg2`       | gradient norm of contracted Gaussian geminal, ![$\|\nabla \dot f^{\text{cGTG}}_{12}\|^2$](https://latex.codecogs.com/svg.latex?%5Cinline%20%7C%20%5Cnabla%20%5Cdot%20f%5E%7B%5Ctext%7BcGTG%7D%7D_%7B12%7D%7C%5E2)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                              | same as `Operator::cgtg`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 |
| `Operator::stg`            | Slater geminal, ![$f^{\text{STG}}_{12} \equiv \exp(-\zeta r_{12})$](https://latex.codecogs.com/svg.latex?%5Cinline%20f%5E%7B%5Ctext%7BSTG%7D%7D_%7B12%7D%20%5Cequiv%20%5Cexp%28-%5Czeta%20r_%7B12%7D%29)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                       | `Real = 0`, geminal exponent parameter ![$\zeta$](https://latex.codecogs.com/svg.latex?%5Cinline%20%5Czeta)                                                                                                                                                                                                                                                                                                                                                                                                              |
| `Operator::yukawa`         | Slater geminal times Coulomb, ![$f^{\text{STG}}_{12}/r_{12}$](https://latex.codecogs.com/svg.latex?%5Cinline%20f%5E%7B%5Ctext%7BSTG%7D%7D_%7B12%7D/r_%7B12%7D)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 | same as `Operator::stg`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                  |
| `Operator::r12`            | the anti-Coulomb kernel, ![$r_{12} \equiv \|\vec{r}_1 - \vec{r}_2\|$](https://latex.codecogs.com/svg.latex?%5Cinline%20r_%7B12%7D%20%5Cequiv%20%7C%5Cvec%7Br%7D_1%20-%20%5Cvec%7Br%7D_2%7C)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    | none                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     |
| `Operator::erf_coulomb`    | the erf-attenuated Coulomb kernel, ![$\text{erf}(\omega r_{12})/r_{12}$](https://latex.codecogs.com/svg.latex?%5Cinline%20%5Ctext%7Berf%7D%28%5Comega%20r_%7B12%7D%29/r_%7B12%7D)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                              | `Real = 0`, inverse lengthscale ![$\omega$](https://latex.codecogs.com/svg.latex?%5Cinline%20%5Comega)                                                                                                                                                                                                                                                                                                                                                                                                                   |
| `Operator::erfc_coulomb`   | the erfc-attenuated Coulomb kernel, ![$\text{erfc}(\omega r_{12})/r_{12}$](https://latex.codecogs.com/svg.latex?%5Cinline%20%5Ctext%7Berfc%7D%28%5Comega%20r_%7B12%7D%29/r_%7B12%7D)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                           | `Real = 0`, inverse lengthscale ![$\omega$](https://latex.codecogs.com/svg.latex?%5Cinline%20%5Comega)                                                                                                                                                                                                                                                                                                                                                                                                                   |
| `Operator::erfx_coulomb`   | superposition of `Operator::erf_coulomb` and `Operator::erfc_coulomb` ![$(\lambda \text{erf}(\omega r_{12}) + \sigma \text{erfc}(\omega r_{12}) )/r_{12}$](https://latex.codecogs.com/svg.latex?%5Cinline%20%28%5Clambda%20%5Ctext%7Berf%7D%28%5Comega%20r_%7B12%7D%29%20%2B%20%5Csigma%20%5Ctext%7Berfc%7D%28%5Comega%20r_%7B12%7D%29%29/r_%7B12%7D)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                          | `std::array<Real, 3> = {0, 0, 0}`, {inverse lengthscale ![$\omega$](https://latex.codecogs.com/svg.latex?%5Cinline%20%5Comega), long-range weight ![$\lambda$](https://latex.codecogs.com/svg.latex?%5Cinline%20%5Clambda), short-range weight ![$\lambda$](https://latex.codecogs.com/svg.latex?%5Cinline%20%5Csigma)}                                                                                                                                                                                                  |
| `Operator::coulomb_opop`   | RKB Coulomb, (a b \| (σ·p c)† (σ·p d)) with σ·p on the second pair (4- and 3-center), 4 folded Pauli components; see [RKB integrals](#relativistic-rkb-integrals) | none |
| `Operator::coulomb_op`     | RKB 3-center integrals (P \| μ σ·p ν) with a single σ·p, 3 Cartesian components; 3-center only; see [RKB integrals](#relativistic-rkb-integrals) | none |
| `Operator::opop_coulomb_opop` | RKB Coulomb with σ·p on all four functions, ((σ·p a)† (σ·p b) \| (σ·p c)† (σ·p d)), 16 = 4 × 4 folded Pauli components; see [RKB integrals](#relativistic-rkb-integrals) | none |
| `Operator::op_coulomb_op`  | Gaunt-type (a σ·p b \| c σ·p d), 9 components (SO(3) irreps of the derivative dyadic); see [RKB integrals](#relativistic-rkb-integrals) | none |
| `Operator::erf_nuclear`    | the erf-attenuated Coulomb potential due to point charges, ![$- \sum\limits_{I=1}^{\text{\# of charges}} Z_I \text{erf}\left( \omega \|\vec{r} - \vec{R}_I\| \right)/ \|\vec{r} - \vec{R}_I\|$](https://latex.codecogs.com/svg.latex?%5Cinline%20-%20%5Csum%5Climits_%7BI%3D1%7D%5E%7B%5Ctext%7B%5C%23%20of%20charges%7D%7D%20Z_I%20%5Ctext%7Berf%7D%5Cleft%28%20%7C%5Cvec%7Br%7D%20-%20%5Cvec%7BR%7D_I%7C%20%5Cright%29/%20%7C%5Cvec%7Br%7D%20-%20%5Cvec%7BR%7D_I%7C)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                         | `std::tuple<Real, std::vector<std::pair<Real, std::array<Real, 3>>>> = {0,{}}`, attenuation parameter + vector of ![$\{Z_I,\vec{R}_I\}$](https://latex.codecogs.com/svg.latex?%5Cinline%20%5C%7BZ_I%2C%5Cvec%7BR%7D_I%5C%7D) pairs                                                                                                                                                                                                                                                                                       |
| `Operator::erfc_nuclear`   | the erfc-attenuated Coulomb potential due to point charges, ![$- \sum\limits_{I=1}^{\text{\# of charges}} Z_I \text{erfc}\left( \omega \|\vec{r} - \vec{R}_I\| \right)/ \|\vec{r} - \vec{R}_I\|$](https://latex.codecogs.com/svg.latex?%5Cinline%20-%20%5Csum%5Climits_%7BI%3D1%7D%5E%7B%5Ctext%7B%5C%23%20of%20charges%7D%7D%20Z_I%20%5Ctext%7Berfc%7D%5Cleft%28%20%7C%5Cvec%7Br%7D%20-%20%5Cvec%7BR%7D_I%7C%20%5Cright%29/%20%7C%5Cvec%7Br%7D%20-%20%5Cvec%7BR%7D_I%7C)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                      | same as `Operator::erf_nuclear`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                          |
| `Operator::erfx_nuclear`   | superposition of `Operator::erf_nuclear` and `Operator::erfc_nuclear` ![$- \sum\limits_{I=1}^{\text{\# of charges}} Z_I (\lambda \text{erf}(\omega \|\vec{r} - \vec{R}_I\|) + \sigma \text{erfc}(\omega \|\vec{r} - \vec{R}_I\|) )/\|\vec{r} - \vec{R}_I\|$](https://latex.codecogs.com/svg.latex?%5Cinline%20-%20%5Csum%5Climits_%7BI%3D1%7D%5E%7B%5Ctext%7B%5C%23%20of%20charges%7D%7D%20Z_I%20%28%5Clambda%20%5Ctext%7Berf%7D%28%5Comega%20%5C%7C%5Cvec%7Br%7D%20-%20%5Cvec%7BR%7D_I%5C%7C%29%20%2B%20%5Csigma%20%5Ctext%7Berfc%7D%28%5Comega%20%5C%7C%5Cvec%7Br%7D%20-%20%5Cvec%7BR%7D_I%5C%7C%29%20%29%2F%5C%7C%5Cvec%7Br%7D%20-%20%5Cvec%7BR%7D_I%5C%7C)                                                                                                                                                                                                                                                                                                                                                                                                 | `std::tuple<std::array<Real, 3>, std::vector<std::pair<Real, std::array<Real, 3>>>> = {{0, 0, 0},{}}`, {inverse lengthscale ![$\omega$](https://latex.codecogs.com/svg.latex?%5Cinline%20%5Comega), long-range weight ![$\lambda$](https://latex.codecogs.com/svg.latex?%5Cinline%20%5Clambda), short-range weight ![$\lambda$](https://latex.codecogs.com/svg.latex?%5Cinline%20%5Csigma)} + vector of ![$\{Z_I,\vec{R}_I\}$](https://latex.codecogs.com/svg.latex?%5Cinline%20%5C%7BZ_I%2C%5Cvec%7BR%7D_I%5C%7D) pairs |

Note that if you want to compute integrals over multiple basis sets, the second and third params (`max_prim` and `max_l`) must be the maximum values of all basis sets that you need to use. These parameters will determine how much memory each engine will reserve.

In this example only 3 parameters are provided to the constructor; these parameters do not have
defaults and can always be specified. Several more parameters can be set to non-default values. The most important is the fourth parameter that specifies the order of geometric derivatives. Its default value is 0, i.e. the engine will compute non-differentiated integrals by default. The maximum allowed value is 2 (can be increased, if needed: please contact the developer). Other defaulted parameters will be illustrated below.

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

Another example are electric (Cartesian) multipole integrals. The default is to use the coordinate system origin, {0,0,0}, to define the multipole expansion. If a different point is to be used for the multipole expansion its Cartesian coordinates must be provided, as an `array<double,3>`, via `set_params`:

```C++
Engine mu_engine(Operator::emultipole1, // will compute overlap + electric dipole moments
                 obs.max_nprim(), obs.max_l());
mu_engine.set_params(array<double,3>{2.0, 3.0, 4.0}); // use x=2,y=3,z=4 as the multipole origin
```

Making engines for _two_-body integrals is equally simple:

```C++
Engine eri_engine(Operator::coulomb, obs.max_nprim(), obs.max_l());
```

Several other two-body kernel types are supported. For example, range-separated DFT methods require integrals over erf(c)-attenuated Coulomb kernel:
```C++
// (lambda erf(omega r12) + sigma erfc(omega r12))/r12 = 
// sigma / r12 - (sigma - lambda) erf(omega r12) / r12
double omega = 1.2;
double lambda = 0.3;
double sigma = 0.7;
Engine erfxcoulomb_engine(Operator::erfx_coulomb, obs.max_nprim(), obs.max_l());
erfxcoulomb_engine.set_params(std::array{omega, lambda, sigma});
```
Yukawa kernel (aka exponentially-attenuated Coulomb) is also supported as of version 2.6.0:
```C++
double gamma = 1.0;
Engine yukawa_engine(Operator::yukawa, obs.max_nprim(), obs.max_l());
yukawa_engine.set_params(gamma);
```

Explicitly correlated (R12/F12) methods typically use exponential (Slater-type) correlation kernel, whose integrals are available in libint 2.6.0 and later:
```C++
double gamma = 1.0;
Engine stg_engine(Operator::stg, obs.max_nprim(), obs.max_l());
stg_engine.set_params(gamma);
```
Prior to 2.6.0 integrals over Slater-type geminal kernel were computed by expanding it into Gaussian geminals. Several integrals over general contracted Gaussian geminal are supported and can be used to evaluate integrals over suitably-well-behaved spherically-symmetric geminals. For example, to compute integrals over a contracted Gaussian-Type Geminals (cGTG), _f(r12) = 0.1 exp(-0.2 r12<sup>2</sup>) - 0.3 exp(-0.4 r12) + 0.5 exp(-0.6 r12)_, use this code:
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

### Generalized Gaussian potential operators (`q_gau` and `op_q_gau_op`)

`Operator::q_gau` and `Operator::op_q_gau_op` use a unified core evaluator parameterized by a list of Gaussian primitives `{(alpha, coefficient)}` per center. Several standard atomic potentials and/or nuclear models are special cases:

| Model                | Primitives `{alpha, coefficient}`                            | # primitives |
|----------------------|--------------------------------------------------------------|:------------:|
| Point nucleus        | `{INFINITY, 1.0}`                                           | 1            |
| Gaussian nucleus     | `{ξ(Z), 1.0}`                                              | 1            |
| erf-attenuated       | `{ω*ω, 1.0}`                                        | 1            |
| erfc-attenuated      | `{INFINITY, 1.0}, {ω*ω, -1.0}`                      | 2            |
| erfx                 | `{INFINITY, σ}, {ω*ω, -(σ-λ)}`          | 2            |
| SAP                  | `{INFINITY, 1.0}, {a1, c1/q}, {a2, c2/q}, ...`             | 1 + n        |
| SAP + Gaussian nucleus | `{ξ(Z), 1.0}, {a1, c1/q}, {a2, c2/q}, ...`                | 1 + n        |

Convenience functions create the per-center data:

```C++
#include <libint2.hpp>
using namespace libint2;

auto atoms = read_dotxyz(input_file);
auto point_charges = make_point_charges(atoms);

// point nuclei
auto data_pt = make_q_gau_data(NuclearModel::PointCharge, atoms);

// single Gaussian (finite) nuclei
auto data_gau = make_q_gau_data(NuclearModel::GaussianCharge, atoms);

// point nuclei + SAP correction from a named basis set
auto data_sap = make_q_gau_data(NuclearModel::PointCharge, atoms, "sap_grasp_large");

// Gaussian nuclei + SAP correction
auto data_sap_finite = make_q_gau_data(NuclearModel::GaussianCharge, atoms, "sap_grasp_large");

// erf / erfc / erfx models
auto data_erf  = make_q_gau_data_erf(omega, atoms);
auto data_erfc = make_q_gau_data_erfc(omega, atoms);
auto data_erfx = make_q_gau_data_erfx(omega, lambda, sigma, atoms);
```

Using `Operator::q_gau` (scalar nuclear attraction with generalized potential):

```C++
// create engine, params = tuple of {per-center data, point charges}
Engine q_engine(Operator::q_gau, obs.max_nprim(), obs.max_l());
q_engine.set_params(std::make_tuple(data_sap, point_charges));

// compute shell set — results()[0] contains the integral matrix block
q_engine.compute(obs[s1], obs[s2]);
const auto* buf = q_engine.results()[0];  // single component
```

Using `Operator::op_q_gau_op` (relativistic (sigma.p) V (sigma.p) with generalized potential):

```C++
// same params format as q_gau
Engine w_engine(Operator::op_q_gau_op, obs.max_nprim(), obs.max_l());
w_engine.set_params(std::make_tuple(data_sap, point_charges));

w_engine.compute(obs[s1], obs[s2]);
// 4 quaternionic components: scalar, x, y, z
const auto* W_scalar = w_engine.results()[0];  // p.Vp (spin-free)
const auto* W_x      = w_engine.results()[1];  // (p x Vp)_x
const auto* W_y      = w_engine.results()[2];  // (p x Vp)_y
const auto* W_z      = w_engine.results()[3];  // (p x Vp)_z
```

The `Operator::opVop` operator uses the same quaternionic component ordering (scalar, x, y, z) but takes point-charge parameters only (same as `Operator::nuclear`):

```C++
Engine opVop_engine(Operator::opVop, obs.max_nprim(), obs.max_l());
opVop_engine.set_params(point_charges);

opVop_engine.compute(obs[s1], obs[s2]);
// results()[0] = scalar, [1] = x, [2] = y, [3] = z
```

For full per-center control (e.g., different models for QM vs MM atoms), construct the data manually using the `GaussianPotentialPrimitive` struct:

```C++
GaussianPotentialCentersData centers(point_charges.size());
// QM atom — finite nuclear + SAP correction
centers[0] = std::make_shared<const GaussianPotentialData>(
    GaussianPotentialData{
        {chemistry::gaussian_nuclear_exponent(Z), 1.0},  // finite nuclear
        {alpha1, c1 / Z}, {alpha2, c2 / Z}               // SAP correction
    });
// MM point charge — bare Coulomb
static auto pt = std::make_shared<const GaussianPotentialData>(
    GaussianPotentialData{{INFINITY, 1.0}});
centers[1] = pt;
// Ghost atom — no potential
centers[2] = nullptr;
```

## compute integrals

Using the engines to compute integrals is trivial. Here's how to compute the entire set of
overlap integrals:

```C++

auto shell2bf = obs.shell2bf(); // maps shell index to basis function index
                                // shell2bf[0] = index of the first basis function in shell 0
                                // shell2bf[1] = index of the first basis function in shell 1
                                // ...
const auto& buf_vec = s_engine.results(); // will point to computed shell sets
                                          // const auto& is very important!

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

What about dipole integrals, for example? Calling `compute` method on `mu_engine` will compute multiple (namely, _four_) shell blocks, one block per corresponding operator in the integral
set computed by that engine. The 4 shell blocks correspond to overlap followed by the integrals over x, y, and z compoments of the electric dipole operator. Here's a code snippet that shows how to digest the integrals:
```C++
const auto& buf_vec = mu_engine.results(); // will point to computed shell sets
                                           // const auto& is very important!
for(auto s1=0; s1!=obs.size(); ++s1) {
  for(auto s2=0; s2!=obs.size(); ++s2) {

    cout << "compute shell set {" << s1 << "," << s2 << "} ... ";
    mu_engine.compute(obs[s1], obs[s2]);
    cout << "done" << endl;

    auto bf1 = shell2bf[s1];  // first basis function in first shell
    auto n1 = obs[s1].size(); // number of basis functions in first shell
    auto bf2 = shell2bf[s2];  // first basis function in second shell
    auto n2 = obs[s2].size(); // number of basis functions in second shell

    auto s_shellset = buf_vec[0];  // skipped nullptr check for simplicity
    auto mu_x_shellset = buf_vec[1];
    auto mu_y_shellset = buf_vec[2];
    auto mu_z_shellset = buf_vec[3];
    cout << "e.g. z dipole integrals:" << endl;
    for(auto f1=0; f1!=n1; ++f1)
      for(auto f2=0; f2!=n2; ++f2)
        cout << "  " << bf1+f1 << " " << bf2+f2 << " " << mu_z_shellset[f1*n2+f2] << endl;
  }
}
```
Computing shell-sets of multiple related operators together is again done for the sake of efficiency.

Similarly, an engine constructed with `Operator::emultipole2` will return _10_ shell blocks at a time. The first 4 are the same as in the `emultipole1` case, followed by the 6 unique components of the Cartesian quadrupole operators: xx, xy, xz, yy, yz, and zz.

It is sometimes conventient to evaluate target integrals multiplied by some constant scalar factor. It is possible to pass the scaling factor to the engine via `Engine::prescale_by()` before calling `compute():
```C++
mu_engine.prescale_by(2);
assert(mu_engine.prescaled_by() == 2);
// now mu_engine.compute() returns target integrals scaled by 2
```
The engine's scaling factor can be reset as often as necessary. Copies on an engine inherit its scaling factor. Note that scaling of the integrals happens before screening (hence `prescale`), so it may be needed to adjust the precision accordingly.

NB The method by which the integrals are returned has changed in version 2.2 in order to minimize the number of copies performed by `Engine::compute` internally. Instead of returning
a pointer to the beginning of a memory region containing the consecutive shell-sets of integrals, `compute` sets the pointers to each shell-set in the vector of pointers the reference to which is obtained by `Engine::results()`. If all integrals are zero, the first element of this vector will be `nullptr` (again, this is more efficient than filling in memory block with zeroes).

***

# API in more detail

## Normalization and layout conventions

By default, libint follows a _revised_ Common Component Architecture (CCA) standard for normalization and layout conventions; the base version of the CCA standard is described in Appendix B of [J. Comp. Chem. 29, 562 (2008)](http://dx.doi.org/10.1002/jcc.20815). Although libint libraries can be configured to use non-default orderings for Cartesian and solid harmonic Gaussians, for example to be used in applications that do not use the CCA standard, the following description with focus primarily on the CCA standard.

### _Cartesian_ Gaussian ordering and normalization
- In the CCA standard a Cartesian shell contains basis functions in lexicographic ordering. The ordering for the four smallest shells is illustrated in the table below.

| L   | Label | Layout |
| --- | ----- | ------ |
| 0   | _s_     | s      |
| 1   | _p_     | x, y, z |
| 2   | _d_     | x<sup>2</sup>, xy, xz, y<sup>2</sup>, yz, z<sup>2</sup> |
| 3   | _f_     | x<sup>3</sup>, x<sup>2</sup>y, x<sup>2</sup>z, xy<sup>2</sup>, xyz, xz<sup>2</sup>, y<sup>3</sup>, y<sup>2</sup>z, yz<sup>2</sup>, z<sup>3</sup> |

- Nonstandard (non-CCA) orderings of Cartesian shells can be specified by giving configure the `--with-cartgauss-ordering` option when configuring the libint compiler, before generating a libint library;
- The contraction coefficients of published basis sets usually are set so that at least some basis functions are normalized to unity. However, since some basis sets are not normalized by default, the default behavior is to rescale contraction coefficients to ensure unit normalization of all solid harmonics Gaussians and the axis-aligned (x<sup>l</sup>, y<sup>l</sup>, z<sup>l</sup>) Cartesian Gaussians. To change the default behavior call `Shell::do_enforce_unit_normalization(false)` before using libint.
- The default (CCA) normalization convention for Cartesian Gaussians specifies the same normalization constant for every Gaussian in a Cartesian shell. This means that, for examle, in a _d_ shell norms of functions {x<sup>2</sup>, y<sup>2</sup>, z<sup>2</sup>} differ from those of the {xy, xz, yz} functions. Specifically, the ![$\{n_x, n_y, n_z \}$](https://latex.codecogs.com/svg.latex?%5C%7Bn_x%2C%20n_y%2C%20n_z%20%5C%7D) component of a Cartesian shell needs to be multiplied by ![$\sqrt{\frac{(2(n_x + n_y + n_z)-1)!!}{(2n_x - 1)!!(2n_y - 1)!!(2n_z - 1)!!}}$](https://latex.codecogs.com/svg.latex?%5Csqrt%7B%5Cfrac%7B%282%28n_x%20+%20n_y%20+%20n_z%29-1%29%21%21%7D%7B%282n_x%20-%201%29%21%21%282n_y%20-%201%29%21%21%282n_z%20-%201%29%21%21%7D%7D). This means that by default only the _axis-aligned_ components of a Cartesian shell (i.e. with all quanta aligned on one axis, e.g. x<sup>3</sup>, y<sup>3</sup>, and z<sup>3</sup> in an _f_ shell) will be normalized to unity. To force every Cartesian Gaussian in a shell to have same norm call `Engine::set(CartesianShellNormalization::uniform)` before calling compute.

### _Solid Harmonic_ Gaussians ordering and normalization
- The definition of unit-normalized real solid harmonics ![$R^{\pm}_{l,|m|}$](https://latex.codecogs.com/svg.latex?R%5E%7B%5Cpm%7D_%7Bl%2C%7Cm%7C%7D) used by libint was taken from [Int. J. Quantum Chem. 54, 83 (1995)](http://dx.doi.org/10.1002/qua.560540202); it coincides with the definitions of the real solid harmonics elsewhere, e.g. in [WikiPedia]https://en.wikipedia.org/wiki/Solid_harmonics#Real_form). N.B. The _complex_ solid harmonics in the IJQC paper do not include the traditional (for the quantum mechanics) Condon-Shortley phase (compare [this list](https://en.wikipedia.org/wiki/Table_of_spherical_harmonics#Spherical_harmonics) to Table I in the IJQC paper).
- The CCA standard orders the solid harmonics with ![$R^{-}_{l,|m|}$](https://latex.codecogs.com/svg.latex?%5Cinline%20R%5E%7B-%7D_%7Bl%2C%7Cm%7C%7D) appearing first with _|m|_ decreasing from _l_ to _1_, followed by ![$R^{+}_{l,|m|}$](https://latex.codecogs.com/svg.latex?%5Cinline%20R%5E%7B&plus;%7D_%7Bl%2C%7Cm%7C%7D) with _|m|_ increasing from _0_ to _l_: ![$R^-_{l,l}, R^-_{l,l-1} \dots R^-_{l,1}, R^+_{l,0} R^+_{l,1} \dots R^+_{l,l}$](https://latex.codecogs.com/svg.latex?%5Cinline%20R%5E-_%7Bl%2Cl%7D%2C%20R%5E-_%7Bl%2Cl-1%7D%20%5Cdots%20R%5E-_%7Bl%2C1%7D%2C%20R%5E&plus;_%7Bl%2C0%7D%20R%5E&plus;_%7Bl%2C1%7D%20%5Cdots%20R%5E&plus;_%7Bl%2Cl%7D). For example, the following table lists the CCA-ordered solid harmonic shells as linear combinations of Cartesian Gaussians, with Cartesians normalized according to the default axis-aligned convention described above:

| L | CCA Solid Harmonic Shell           |
| --------     | ------           |
| 0  | 1 |
| 1  | ![$y, z, x$](https://latex.codecogs.com/svg.latex?%5Cinline%20y%2Cz%2Cx) |
| 2  | ![$\sqrt{3}xy, \sqrt{3}yz, z^2 - (x^2+y^2)/2, \sqrt{3}xz, (x^2-y^2)/\sqrt{2}$](https://latex.codecogs.com/svg.latex?%5Cinline%20%5Csqrt%7B3%7Dxy%2C%20%5Csqrt%7B3%7Dyz%2C%20z%5E2%20-%20%28x%5E2&plus;y%5E2%29/2%2C%20%5Csqrt%7B3%7Dxz%2C%20%5Csqrt%7B3%7D%28x%5E2-y%5E2%29/2) |
| 3  | ![$ \sqrt{10} (3 x^2 y - y^3)/4, \sqrt{15} xyz, \sqrt{6} ( yz^2 - (x^2 y + y^3)/4 ), z^3 - 3 (x^2 z + y^2  z)/2, \sqrt{6} ( xz^2 - (x^3 +  xy^2)/4 ), \sqrt{15} (x^2z - y^2z)/2, \sqrt{10} ( x^3 - 3 x y^2)/4$](https://latex.codecogs.com/svg.latex?%5Cinline%20%5Csqrt%7B10%7D%20%283%20x%5E2%20y%20-%20y%5E3%29/4%2C%20%5Csqrt%7B15%7D%20xyz%2C%20%5Csqrt%7B6%7D%20%28%20yz%5E2%20-%20%28x%5E2%20y%20&plus;%20y%5E3%29/4%20%29%2C%20z%5E3%20-%203%20%28x%5E2%20z%20&plus;%20y%5E2%20z%29/2%2C%20%5Csqrt%7B6%7D%20%28%20xz%5E2%20-%20%28x%5E3%20&plus;%20xy%5E2%29/4%20%29%2C%20%5Csqrt%7B15%7D%20%28x%5E2z%20-%20y%5E2z%29/2%2C%20%5Csqrt%7B10%7D%20%28%20x%5E3%20-%203%20x%20y%5E2%29/4) |
 - Nonstandard (non-CCA) orderings of solid harmonics shells can be specified by giving configure the `--with-shgauss-ordering` option when configuring the libint compiler, before generating a libint library. The only non-CCA choice right now is the ordering used in the [Gaussian](http://gaussian.com/) program, defined as follows: ![$R^{+}_{l,0}, R^{+}_{l,1}, R^{-}_{l,1}, R^{+}_{l,2}, R^{-}_{l,2}, \dots$](https://latex.codecogs.com/svg.latex?%5Cinline%20R%5E%7B&plus;%7D_%7Bl%2C0%7D%2C%20R%5E%7B&plus;%7D_%7Bl%2C1%7D%2C%20R%5E%7B-%7D_%7Bl%2C1%7D%2C%20R%5E%7B&plus;%7D_%7Bl%2C2%7D%2C%20R%5E%7B-%7D_%7Bl%2C2%7D%2C%20%5Cdots)
- Every function in a solid harmonic shell is normalized to unity.

### Shell-set conventions:
Shell-sets (or, shell blocks) are packed similarly to how matrices are packed in row-major order, i.e. the last shell set is least significant. Thus a (_p_|_p_) shell-set of overlap integrals has the following layout: (x|x), (x|y), (x|z), (y|x), (y|y), (y|z), (z|x), (z|y), (z|z). Integrals use chemists (Mulliken) convention for function ordering. E.g. for standard 2-body integrals function 1 and 2 depend on the position of particle 1 and belong to Dirac bra and ket, respectively; functions 3 and 4 similarly depend on particle 2 position, etc.

### Operator conventions:
- Sizes and layouts of operator sets are specific to each operator set, and are currently known at compile time (this may change in the future). The layout of operator sets currently supported by libint is shown in the table below.

| Operator set  | Layout                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                |
|---------------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| emultipole1   | overlap, μ<sub>x</sub>, μ<sub>y</sub>, μ<sub>z</sub>                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                  |
| emultipole2   | overlap, μ<sub>x</sub>, μ<sub>y</sub>, μ<sub>z</sub>, q<sub>xx</sub>, q<sub>x</sub>, q<sub>xz</sub>, q<sub>yy</sub>, q<sub>yz</sub>, q<sub>zz</sub>                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   |
| emultipole3   | overlap, μ<sub>x</sub>, μ<sub>y</sub>, μ<sub>z</sub>, q<sub>xx</sub>, q<sub>x</sub>, q<sub>xz</sub>, q<sub>yy</sub>, q<sub>yz</sub>, q<sub>zz</sub>, o<sub>xxx</sub>, o<sub>xxxy</sub>, o<sub>xxz</sub>, o<sub>xyy</sub>, o<sub>xyz</sub>, o<sub>xzz</sub>, o<sub>yyy</sub>, o<sub>yyz</sub>, o<sub>yzz</sub>, o<sub>zzz</sub>                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                        |
| sphemultipole | This operator set includes spherical electric multipole moments, ![$\mathcal{N}^{\pm}_{l,m}$](https://latex.codecogs.com/svg.latex?%5Cinline%20%5Cmathcal%7BN%7D%5E%7B%5Cpm%7D_%7Bl%2Cm%7D), of order up to ![$l_{\rm max}$](https://latex.codecogs.com/svg.latex?%5Cinline%20l_%7B%5Crm%20max%7D) (for a total of ![$(l_{\rm max}+1)^2$](https://latex.codecogs.com/svg.latex?%5Cinline%20%28l_%7B%5Crm%20max%7D&plus;1%29%5E2) operators), in the order of increasing _l_, with the operators of same _l_ but different _m_ ordered according to the solid harmonics Gaussian ordering described above. For example, for the CCA standard solid harmonics ordering the operators will appear in the following order: ![$\mathcal{N}^+_{0,0} , \mathcal{N}^-_{1,1}, \mathcal{N}^+_{1,0}, \mathcal{N}^+_{1,1}, \mathcal{N}^-_{2,2}, \mathcal{N}^-_{2,1}, \mathcal{N}^+_{2,0}, \mathcal{N}^+_{2,1}, \mathcal{N}^+_{2,2} \dots$](https://latex.codecogs.com/svg.latex?%5Cinline%20%5Cmathcal%7BN%7D%5E&plus;_%7B0%2C0%7D%20%2C%20%5Cmathcal%7BN%7D%5E-_%7B1%2C1%7D%2C%20%5Cmathcal%7BN%7D%5E&plus;_%7B1%2C0%7D%2C%20%5Cmathcal%7BN%7D%5E&plus;_%7B1%2C1%7D%2C%20%5Cmathcal%7BN%7D%5E-_%7B2%2C2%7D%2C%20%5Cmathcal%7BN%7D%5E-_%7B2%2C1%7D%2C%20%5Cmathcal%7BN%7D%5E&plus;_%7B2%2C0%7D%2C%20%5Cmathcal%7BN%7D%5E&plus;_%7B2%2C1%7D%2C%20%5Cmathcal%7BN%7D%5E&plus;_%7B2%2C2%7D%20%5Cdots) |
| q_gau         | single component (scalar nuclear attraction with generalized Gaussian potential)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                            |
| opVop         | <bf>p</bf> · V <bf>p</bf> (scalar), (<bf>p</bf> ⤬ V <bf>p</bf>)<sub>x</sub>, (<bf>p</bf> ⤬ V <bf>p</bf>)<sub>y</sub>, (<bf>p</bf> ⤬ V <bf>p</bf>)<sub>z</sub>                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                          |
| op_q_gau_op   | same as opVop (scalar, x, y, z) but with generalized Gaussian potential                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   |
| opemuop       | 4·k + q: k ∈ {x, y, z} the dipole direction (slow), q ∈ {0: scalar, 1-3: x, y, z} the folded Pauli component (fast), as for opVop |
| giao_overlap, giao_kinetic, giao_nuclear, angular_momentum | x, y, z |
| coulomb_opop  | 0: ∇<sub>C</sub>·∇<sub>D</sub>, 1-3: (∇<sub>C</sub>×∇<sub>D</sub>)<sub>x,y,z</sub> (see [RKB integrals](#relativistic-rkb-integrals)) |
| coulomb_op    | ∂/∂D<sub>x</sub>, ∂/∂D<sub>y</sub>, ∂/∂D<sub>z</sub> of the second AO function |
| opop_coulomb_opop | 4·q<sub>1</sub> + q<sub>2</sub>, q<sub>1</sub> (pair ab) and q<sub>2</sub> (pair cd) ∈ {0: ∇·∇, 1-3: (∇×∇)<sub>x,y,z</sub>} |
| op_coulomb_op | SO(3) irreps of T<sub>ij</sub> = (a ∂<sub>B,i</sub> b \| c ∂<sub>D,j</sub> d): trace, T<sub>yz</sub>−T<sub>zy</sub>, T<sub>zx</sub>−T<sub>xz</sub>, T<sub>xy</sub>−T<sub>yx</sub>, T<sub>xx</sub>−T<sub>yy</sub>, 2T<sub>zz</sub>−T<sub>xx</sub>−T<sub>yy</sub>, T<sub>xy</sub>+T<sub>yx</sub>, T<sub>xz</sub>+T<sub>zx</sub>, T<sub>yz</sub>+T<sub>zy</sub> |

- Shell-sets of operator sets laid out so that the operator index is most significant. E.g. the (_p_|_p_) shell-set of operator set `emultipole1` is laid out with all overlap integrals first (shell-set 0), then all x-dipole integrals (shell-set 1), etc.: (x|x), (x|y), (x|z), (y|x), (y|y), (y|z), (z|x), (z|y), (z|z), (x|μ<sub>x</sub>|x), (x|μ<sub>x</sub>|y), (x|μ<sub>x</sub>|z), (y|μ<sub>x</sub>|x), (y|μ<sub>x</sub>|y), (y|μ<sub>x</sub>|z), (z|μ<sub>x</sub>|x), (z|μ<sub>x</sub>|y), (z|μ<sub>x</sub>|z), (x|μ<sub>y</sub>|x), (x|μ<sub>y</sub>|y), (x|μ<sub>y</sub>|z), (y|μ<sub>y</sub>|x), (y|μ<sub>y</sub>|y), (y|μ<sub>y</sub>|z), (z|μ<sub>y</sub>|x), (z|μ<sub>y</sub>|y), (z|μ<sub>y</sub>|z), (x|μ<sub>z</sub>|x), (x|μ<sub>z</sub>|y), (x|μ<sub>z</sub>|z), (y|μ<sub>z</sub>|x), (y|μ<sub>z</sub>|y), (y|μ<sub>z</sub>|z), (z|μ<sub>z</sub>|x), (z|μ<sub>z</sub>|y), (z|μ<sub>z</sub>|z).

### Geometric derivatives
- libint currently supports computation of arbitrary-order geometric derivative integrals;
  this interface has supported arbitrary-order derivatives since version 2.7.0 (versions 2.6.0 and older only exposed up to 2nd-order derivatives of 2-body integrals).
- N.B. geometric derivatives denote derivatives of the integral with respect to the shell origins; total derivatives with respect to geometric coordinates in the case where multiple shells share the same center can be computed trivially.
- The number of derivatives depends on the derivative order, number of Gaussian functions in the integral, and whether the operator is depends on geometric coordinates or not:
  - _Position-independent_ operators (all two-body operators, plus overlap and kinetic energy operators) and well as some _position-dependent_ operators (multipole operators): the number of derivatives of order _n_ of an integral over _k_ Gaussians is computed as _(3*k) * (3*k+1) * ... * (3*k+n-1) / n!_. For example:
    - number of 1st derivatives of 2-center integrals = 6, ordered as: d/dx<sub>1</sub> d/dy<sub>1</sub>, d/dz<sub>1</sub>, d/dx<sub>2</sub>, d/dy<sub>2</sub>, d/dz<sub>2</sub>, where d/dx<sub>1</sub> is the derivative with respect to the x coordinate of the first shell in the integral
    - number of 2nd derivatives of 2-center integrals = 21, ordered as: d2/dx<sub>1</sub>dx<sub>1</sub>, d2/dx<sub>1</sub>dy<sub>1</sub>, d2/dx<sub>1</sub>dz<sub>1</sub>, d2/dx<sub>1</sub>dx<sub>2</sub>, d2/dx<sub>1</sub>dy<sub>2</sub>, d2/dx<sub>1</sub>dz<sub>2</sub>, d2/dy<sub>1</sub>dy<sub>1</sub>, d2/dy<sub>1</sub>dz<sub>1</sub>, d2/dy<sub>1</sub>dx<sub>2</sub>, ... (see Appendix B of [J. Comp. Chem. 29, 562 (2008)](http://dx.doi.org/10.1002/jcc.20815) for more details).
    - number of 2nd derivatives of 4-center integrals = 78
  - For some _position-dependent_ operators (1-body Coulomb operator): geometric derivaties with respect to the operator coordinates are also necessary, hence the number of derivatives of order _n_ of an integral over _k_ Gaussians and operator dependent on _l_ points is computed as _(3*(k+l)) * (3*(k+l)+1) * ... * (3*(k+l)+n-1) / n!_. For example:
    - number of 1st derivatives of nuclear attraction integrals in a molecule with 10 atoms = 36.
    - number of 2nd derivatives of nuclear attraction integrals in a molecule with 10 atoms = 666. Note that many of these derivatives are zero due to the fact that each term in the 1-body Coulomb operator depends on position of a single center only, hence the mixed derivatives with respect to coordinates of different atoms are in general zero. However, the general layout is used to support integrals over operators that depend on pairs and higher-order tuples of centers.
- Derivative index is most significant, hence the first derivatives of operator set `emultipole1` are ordered as follows: shell-set 0 contains the derivative with respect to the x coordinate of the first shell (d/dx<sub>1</sub>) of the overlap integrals, shell-set 1 -- d/dx<sub>1</sub> of the μ<sub>x</sub> integrals, ..., shell-set 4 -- d/dy<sub>1</sub> of the overlap integrals, shell-set 23 -- d/dz<sub>2</sub> of the μ<sub>z</sub> integrals.
- Some operators support low derivative orders only (`operator_traits<Operator::X>::max_deriv_order`): none for `sphemultipole`, first for `giao_nuclear`; `Engine` throws `std::invalid_argument` beyond that.

## 2- and 3-center 2-body integrals
The standard 2-body integrals include 1 functions / particle in bra _and_ ket. The 3-center 2-body integral uses a unit function (primitive spherical Gaussian with zero exponent) for function 2. The 2-center 2-body integral also uses the unit function for function 4. These classes of integrals are described by values `xx_xx`, `xs_xx` and `xs_xs` of enum `BraKet`. To evaluate 2- and 3-center integrals the braket parameter must be provided to the `Engine` constructor,
```c++
BasisSet dfbs("cc-pVDZ-RI", atoms);

Engine eri3_engine(Operator::coulomb, max(obs.max_nprim(), dfbs.max_nprim()),
                   max(obs.max_l(), dfbs.max_l()), 0,
                   std::numeric_limits<real_t>::epsilon(),
                   operator_traits<Operator::coulomb>::default_params(),
                   BraKet::xs_xx);
```
, or reset using `Engine::set` method:
```c++
Engine eri2_engine(Operator::coulomb, dfbs.max_nprim(), dfbs.max_l());
eri2_engine.set(BraKet::xs_xs);
```

To compute the integrals provide only the non-unit shells:
```c++
// this computes what in chemists notation is denoted (dfbs[0] | obs[1], obs[2])
eri3_engine.compute(dfbs[0], obs[1], obs[2]);
```

For 3-center energies `BraKet::xx_xs`, with the fitting function last, can be used instead of `BraKet::xs_xx`. It is an alias that computes the same integrals with the same kernels, only the order of the arguments of `compute` and the layout of the result change:
```c++
eri3_engine.set(BraKet::xx_xs);
// (obs[1], obs[2] | dfbs[0]); the fitting function index is least significant in the result
eri3_engine.compute(obs[1], obs[2], dfbs[0]);
```
Geometric derivatives are only available with `BraKet::xs_xx`.

N.B. The constructor of `Engine` initializes it for the braket passed to it (by default, the 4-center `BraKet::xx_xx` for 2-body operators). If the library supports a higher angular momentum for the fitting function of 3-center integrals than for 4-center integrals, pass the 3-center braket to the constructor, as above, rather than calling `set(BraKet::xs_xx)` afterwards: initializing the 4-center kernels with the higher `max_l` would throw `Engine::lmax_exceeded`.

## relativistic (RKB) integrals

The relativistic restricted kinetic balance (RKB) 2-body integrals are not included in libint libraries by default: the library must be configured with `-DLIBINT2_ENABLE_RKB_ERI=0` (4-center) and/or `-DLIBINT2_ENABLE_RKB_ERI3=0` (3-center); geometric derivatives are not yet supported. `Engine::compute` throws `Engine::missing_kernel` if the library does not include the requested integrals. The 1-body operators `opVop`, `op_q_gau_op` and `opemuop` are included with the other 1-body integrals.

All σ·p operators are evaluated as derivatives of the Gaussians *with respect to their centers*, ∂<sub>X</sub> = −∂/∂**r** for a function centered at **X**. Hence σ·p acting on a ket function contributes +i, and acting on a (complex-conjugated) bra function −i. "Folded" components already contain the products of the Pauli matrices of one electron, reduced with σ<sub>i</sub>σ<sub>j</sub> = δ<sub>ij</sub> + i ε<sub>ijk</sub> σ<sub>k</sub> to a scalar (component 0) and a vector (components 1-3) part q: the 2×2 spin block of that electron is q<sub>0</sub> + i σ·**q**. "Not folded" components are spatial tensors that the user contracts with the Pauli matrices. σ<sub>1</sub> and σ<sub>2</sub> are the Pauli matrices of electrons 1 (pair ab) and 2 (pair cd), in chemists' notation (ab|cd).

| Operator            | # components | σ·p acts on | components                                                                                                                                         | prefactor |
|---------------------|--------------|-------------|----------------------------------------------------------------------------------------------------------------------------------------------------|-----------|
| `coulomb_opop`      | 4            | c and d     | 0: ∇<sub>C</sub>·∇<sub>D</sub>, 1-3: (∇<sub>C</sub>×∇<sub>D</sub>)<sub>x,y,z</sub>, folded                                                          | none: the spin block of electron 2 is q<sub>0</sub> + i σ<sub>2</sub>·**q** |
| `coulomb_op`        | 3            | d           | ∂<sub>D,x</sub>, ∂<sub>D,y</sub>, ∂<sub>D,z</sub> of d, not folded; 3-center only                                                                     | +i: σ<sub>2</sub>·p d = +i Σ<sub>k</sub> σ<sub>2,k</sub> ∂<sub>D,k</sub> d |
| `opop_coulomb_opop` | 16           | a, b, c, d  | 4·q<sub>1</sub> + q<sub>2</sub>, with q<sub>1</sub> (pair ab) and q<sub>2</sub> (pair cd) as for `coulomb_opop`, folded                                | 1 for q<sub>1</sub> = q<sub>2</sub> = 0; i σ<sub>2,q<sub>2</sub></sub> for q<sub>1</sub> = 0; i σ<sub>1,q<sub>1</sub></sub> for q<sub>2</sub> = 0; σ<sub>1,q<sub>1</sub></sub> σ<sub>2,q<sub>2</sub></sub> for q<sub>1</sub>, q<sub>2</sub> ≥ 1 (the −1 of i² is already in the integrals, do not build each electron's block as q<sub>0</sub> + i σ·**q**) |
| `op_coulomb_op`     | 9            | b and d     | SO(3) irreps of T<sub>ij</sub> = (a ∂<sub>B,i</sub> b \| c ∂<sub>D,j</sub> d): 0: trace, 1-3: T<sub>yz</sub>−T<sub>zy</sub>, T<sub>zx</sub>−T<sub>xz</sub>, T<sub>xy</sub>−T<sub>yx</sub>, 4: T<sub>xx</sub>−T<sub>yy</sub>, 5: 2T<sub>zz</sub>−T<sub>xx</sub>−T<sub>yy</sub>, 6-8: T<sub>xy</sub>+T<sub>yx</sub>, T<sub>xz</sub>+T<sub>zx</sub>, T<sub>yz</sub>+T<sub>zy</sub>; not folded | −1: (a σ<sub>1</sub>·p b \| c σ<sub>2</sub>·p d) = −Σ<sub>ij</sub> σ<sub>1,i</sub> σ<sub>2,j</sub> T<sub>ij</sub> |

The 1-body operators `opVop`, `op_q_gau_op` and `opemuop` are folded like `coulomb_opop` and need no prefactor; `opemuop` has 12 = 3 (dipole direction, slow) × 4 (folded Pauli component, fast) components, with the origin of the dipole set by `set_params(std::array<double,3>{...})`.

`coulomb_opop` and `coulomb_op` support 3-center integrals with the fitting function in the bra (`BraKet::xs_xx`) or, via the alias, last (`BraKet::xx_xs`); σ·p always acts on the AO functions. `coulomb_op` exists only for 3-center integrals. The fitting function may be a Cartesian or a solid harmonics shell regardless of `LIBINT2_ERI3_PURE_SH`.

```c++
// 4-center: (a b | (σ·p c)† (σ·p d))
Engine eng4(Operator::coulomb_opop, obs.max_nprim(), obs.max_l());
const auto& buf4 = eng4.results();  // 4 shell sets
eng4.compute(obs[s1], obs[s2], obs[s3], obs[s4]);
// buf4[0] = ∇_C·∇_D, buf4[1..3] = (∇_C × ∇_D)_{x,y,z}

// 3-center: (P | (σ·p μ)† (σ·p ν)); pass the braket to the constructor
Engine eng3(Operator::coulomb_opop,
            std::max(obs.max_nprim(), dfbs.max_nprim()),
            std::max(obs.max_l(), dfbs.max_l()), 0,
            std::numeric_limits<double>::epsilon(),
            operator_traits<Operator::coulomb_opop>::default_params(),
            BraKet::xs_xx);
eng3.compute(dfbs[p], obs[m], obs[n]);
```

N.B. `Operator::opemuop` and the [magnetic operators](#magnetic-london-orbital-integrals) are inserted after the other 1-body operators, hence the numeric values of all 2-body `Operator` enumerators changed when they were introduced; do not store `Operator` values as integers.

## magnetic (London orbital) integrals

The 1-body integrals for magnetic properties are not included in libint libraries by default: the library must be configured with `-DLIBINT2_ENABLE_ONEBODY_MAGNETIC=ON`. `Engine::compute` throws `Engine::missing_kernel` if the library does not include them; use `LIBINT2_TASK_EXISTS_2giao_overlap` to check at compile time.

`giao_overlap`, `giao_kinetic` and `giao_nuclear` are the derivatives at zero field of the integrals over London orbitals (gauge-including atomic orbitals, GIAOs), ω<sub>a</sub>(**r**) = exp(−i/2 (**B** × **A**)·**r**) φ<sub>a</sub>(**r**), with respect to the uniform magnetic field **B**. The derivatives are purely imaginary, ∂O<sub>ab</sub>/∂B<sub>k</sub> = i X<sub>k</sub>; libint computes the real antisymmetric matrices X<sub>k</sub> (k = x, y, z):

| Operator       | X<sub>k</sub>, with **R**<sub>AB</sub> = **A** − **B** |
|----------------|---------------------------------------------------------|
| `giao_overlap` | ½ (**R**<sub>AB</sub> × ⟨a\|**r**\|b⟩)<sub>k</sub> |
| `giao_kinetic` | ½ (**R**<sub>AB</sub> × ⟨a\|**r** T\|b⟩)<sub>k</sub> − ½ ⟨a\|((**r** − **B**) × ∇)<sub>k</sub>\|b⟩ |
| `giao_nuclear` | ½ (**R**<sub>AB</sub> × ⟨a\|**r** V\|b⟩)<sub>k</sub> |

- `giao_kinetic` + `giao_nuclear` is the 1-electron part of the first-order Hamiltonian (h10) of GIAO NMR shieldings, `giao_overlap` is the first-order overlap (s10); the conventions are those of libcint/PySCF. See T. Helgaker and P. Jørgensen, J. Chem. Phys. 95, 2595 (1991).
- The phase origin of the London orbitals is the coordinate origin, i.e. **r** is measured from (0,0,0); these operators take no origin (to use another phase origin translate the system, including the point charges of `giao_nuclear`).
- `angular_momentum` computes (**r** − **O**) × ∇, hence the integrals of the angular momentum operator L<sub>O</sub> = −i (**r** − **O**) × ∇ are −i times the computed (real antisymmetric) matrices; the origin **O** is set by `set_params(std::array<double,3>)`.

```c++
Engine s10_engine(Operator::giao_overlap, obs.max_nprim(), obs.max_l());
const auto& buf = s10_engine.results();  // 3 shell sets: x, y, z
s10_engine.compute(obs[s1], obs[s2]);

Engine v10_engine(Operator::giao_nuclear, obs.max_nprim(), obs.max_l());
v10_engine.set_params(make_point_charges(atoms));

Engine l_engine(Operator::angular_momentum, obs.max_nprim(), obs.max_l());
l_engine.set_params(std::array<double, 3>{{0.0, 0.0, 0.0}});  // the origin
```

Geometric derivatives of these integrals are available if the library was also configured with `-DLIBINT2_DISABLE_ONEBODY_PROPERTY_DERIVS=OFF`:
- the derivatives of the GIAO integrals include the dependence of the London phase factors on the Gaussian centers, i.e. they are the mixed derivatives with respect to the atomic positions and the magnetic field (as needed for vibrational circular dichroism and Raman optical activity with London orbitals);
- the GIAO integrals are not translationally invariant (the phase origin is fixed), hence the derivatives with respect to the two centers do not add up to zero;
- `giao_nuclear` supports first derivatives only, laid out as those of `nuclear` (derivatives with respect to the 2 Gaussian centers, then the point charges);
- the derivatives of `angular_momentum` are with respect to the Gaussian centers (the origin is fixed).

## how `Engine::compute` performs dispatch

`Engine::compute` exists to simplify the use of the API for beginners, and to allow
writing generic code that can handle any operator type, number of shell arguments, and derivative order (e.g. for the purposes of serialization, shell set permutation, etc.). Under the hood it will dispatch the compute command to one of the low-level methods of the `Engine` object. For the sake of performance, for the 2-body integrals these methods are template functions, with their addresses stored in a table through which `Engine::compute` performs the dispatch. However, often you can specialize code for a particular operator type, layout, and derivative order; this makes it possible to improve efficiency of dispatch for the 2-body integrals by avoiding the use of `Engine::compute` and instead calling the underlying compute method for 2-body integrals, `Engine::compute2`, directly. For example, the `eri3_engine.compute(dfbs[0], obs[1], obs[2])` call above can be replaced by `eri3_engine.compute2<Operator::coulomb, BraKet::xs_xx, 0>(dfbs[0], Shell::unit(), obs[1], obs[2])`. See `hartree-fock++.cc` for more examples.

## shell pair precomputation

As of libint `2.4.0-beta.4` it is possible to provide shell pair data to the Engine object when computing 2-body integrals. This makes possible to avoid the overhead of computing the pair data each time `Engine::compute2` is invoked (this typically improves efficiency by few percent). See function `compute_2body_fock` in `hartree-fock++.cc` for an example of how to use precomputed shell pair data.

## thread-safety

Integral engines are not thread-safe, i.e. their non-const member functions, such as `compute()` cannot be simultaneously executed from multiple threads. Therefore the user should create one engine per each thread. This topic is outside the scope of this guide. Refer to `tests/hartree-fock/hartree-fock++.cc` for the examples of how to write parallel code using the libint C++ interface.


