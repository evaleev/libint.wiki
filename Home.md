-----------------------------------------------------------------------------
# libint compiler vs library

Before you read on:

* If you want to know how to _use_ a libint library in your code:
  - if you use C++11 or later (strongly recommended): read [this](https://github.com/evaleev/libint/wiki/using-modern-CPlusPlus-API) instead.
  - if you use pre-2011 C++, C, Fortran, or any other language, refer to the <a href="http://sourceforge.net/projects/libint/files/libint-for-beginners/progman.pdf/download">Libint Programmer's Manual</a>.
* If you want to know how to _generate_ a libint _library_ using the libint _compiler_ , first make sure you really need to do that:
  - if all you want is a basic library that computes integrals necessary to compute energies, use the pre-generated library labeled "lmax=6 library (standard ints only)" from the [latest release](https://github.com/evaleev/libint/releases/latest) of Libint;
  - many codes using libint, e.g. orca and mpqc, already include an appropriately configured libint library and you do not need to generate it yourself;
  - if you _do_ need to make a custom library, _read on_.

-----------------------------------------------------------------------------
# why use the libint compiler

The primary reason to use libint compiler is to generate custom Libint libraries. Most advanced customization, such as implementation of new integral types, recurrence relations, and computation strategies, will require making changes to the compiler. If you are interested in working on the compiler code please consider consulting with one of Libint authors, if possible, to avoid duplication of effort.

-----------------------------------------------------------------------------
# prerequisites

1. Robust C++ compiler with "some" C++11 support;
2. Recent <a href="http://www.boost.org/">boost</a> library;
3. Recent <a href="http://gmplib.org/">GMP</a> library, including C++ support;
4. (optional) Recent <a href="http://mpfr.org/">MPFR</a> library for high-precision (>64bit) testing of the computed integrals;
5. Standard GNU toolchain (make, tar, autoconf);
6. <a href="http://www.doxygen.org/">doxygen</a> and <a href="http://www.latex-project.org/">latex</a> to make compiler documentation.
7. <a href="http://git-scm.com/">Git</a> client.

-----------------------------------------------------------------------------

# getting the source code

The only way to get the compiler source is from the <a href="https://github.com/evaleev/libint">Libint source code repository</a> on <a href="github.com">GitHub</a>. You can use a client, like GitHub app or (our favorite) <a href="http://www.sourcetreeapp.com/">SourceTree</a> app from <a href="">Atlassian</a>.
Or from the command line: <tt>git clone https://github.com/evaleev/libint.git</tt>

-----------------------------------------------------------------------------
# compiling libint compiler

1. enter the top source directory
2. <tt>./autogen.sh</tt>
3. make a separate directory where you will build the compiler (<b>WARNING</b>: BUILD DIRECTORY CANNOT BE LOCATED WITHIN THE SOURCE TREE), and <tt>cd</tt> that directory
4. run <tt>configure</tt> script with appropriate configure command-line options (see the next section for more info). All available options can be listed as such: <tt>[libint_srcdir]/configure --help</tt>. Some information can be passed to configure via standard environmental variables:
    1. CPPFLAGS can be used if the boost library is not in the default compiler search path, e.g. <tt>/path/to/libint/source/configure CPPFLAGS='-I/path/to/boost'</tt>.
    2. CXX can be used to specify the C++ compiler.
    3. CXXFLAGS can be used to specify the C++ compiler flags.

-----------------------------------------------------------------------------
# configuring libint compiler

These are the most useful configure options:

* <b>--enable-eri=N</b> Use this option to enable support for N-th order
derivatives of (4-center) electron repulsion integrals. To disable support for ERIs set N to 'no', or use the --disable-eri option. By default, N=0 (i.e. no derivatives are requested).
* <b>--enable-eri3=N</b> Same as --enable-eri, except for 3-center ERIs.
* <b>--enable-eri2=N</b> Same as --enable-eri, except for 2-center ERIs.
* <b>--with-max-am=L</b> Species the maximum angular momentum
level for the Gaussian basis functions when computing electron repul-
sion integrals. By default, integrals over g-type functions (L=4) are
supported.
* <b>--with-cartgauss-ordering=ORDER</b> Specifies the ordering of cartesian Gaussians in shells. The known values are:
    - standard (default) -- the standard ordering (xxx, xxy, xxz, xyy, xyz, xzz, yyy, ...); this is ordering of the Common Component Architecture (CCA) standard for molecular integral data exchange described in <a href="http://dx.doi.org/10.1002/jcc.20815">“Components for Integral Evaluation in Quantum Chemistry”, J. P. Kenny, C. L. Janssen, E. F. Valeev, and T. L. Windus, J. Comp. Chem. 29, 562 (2008)</a>;
    - intv3  -- the intv3 ordering (yyy, yyz, yzz, zzz, xyy, xyz, xzz, xxy, xxz, xxx) used the by IntV3, the default integral engine of <a href="www.mpqc.org">MPQC</a>; use this to make Libint and IntV3 engines in MPQC interoperable;
    - gamess -- <a href="http://www.msg.ameslab.gov/gamess/">GAMESS</a> ordering (xxx, yyy, zzz, xxy, xxz, yyx, yyz, zzx, zzy, xyz)
    - orca -- <a href="http://cec.mpg.de/forum/">ORCA</a> ordering (hydrid between GAMESS and standard);
    - bagel -- <a href="nubakery.org">BAGEL</a> ordering;
* <b>--with-shell-set=SET</b> The library will support computation of shell sets sets subject to these restrictions:
    - standard -- standard ordering (default). For (ab|cd): l(a) >= l(b), l(c) >= l(d), l(a)+l(b) <= l(c)+l(d). For (b|cd): l(c) >= l(d).
    - orca -- ORCA ordering. For (ab|cd): l(a) <= l(b), l(c) <= l(d), l(a) < l(c) || (l(a) == l(c) && l(b) < l(d)). For (b|cd): l(c) <= l(d).

-----------------------------------------------------------------------------
# generating libint library

this will produce a tarball of libint library that is suitable for independent distribution (it will have its own configure, etc.):
  1. `make export`

-----------------------------------------------------------------------------
# compiling libint library 

Version 2.5.0 and older of the exported libint library is built using GNU Autoconf and [GNU Make](https://www.gnu.org/software/make/). *As of version 2.6.0 the Autoconf build is deprecated*; the exported libint library should be configured with [CMake](https://cmake.org/) and built with [any CMake-supported generator](https://cmake.org/cmake/help/latest/manual/cmake-generators.7.html), e.g. Ninja and GNU Make.

## configuring and building libint library of version 2.6.0 and higher

Prerequisites:
1. C++ compiler that supports the 2011 ISO C++ Standard (any recent compiler will do).
2. [CMake](https://cmake.org/)
3. [Ninja](https://ninja-build.org/) or [GNU Make](https://www.gnu.org/software/make/); the use of Ninja is **strongly** recommended!
  - On MacOS the default `ar` program lacks support for response files (e.g., https://github.com/evaleev/libint/issues/135 and see https://gitlab.kitware.com/cmake/cmake/issues/16731). Thus you should install the GNU `ar` program (e.g., using HomeBrew: `brew install binutils`) and tell CMake to use it (e.g., add `-DCMAKE_AR=/usr/local/opt/binutils/bin/ar` to the CMake command line).
4. (optional) [Eigen](http://eigen.tuxfamily.org/) library is necessary to enable C++11 API.
5. (optional) [Boost](http://boost.org/) Preprocessor library; if not found and Eigen library has been found, libint will use (and install) a bundled copy of Boost.Preprocessor .
6. (optional) a Fortran 2003 compiler to enable Fortran bindings generation

Compilation of the generated library is straightforward:
  1. Unpack the library: <tt>tar -xvzf libint-2.x.y.tgz</tt>
  2. <tt>cd libint-2.x.y</tt>
  3. <tt>cmake . -DCMAKE_INSTALL_PREFIX=[installation prefix] -DCMAKE_CXX_COMPILER=[C++ compiler] CXXFLAGS=[C++ compiler flags]</tt> ; out-of-source builds are also supported
  4. <tt>cmake --build .</tt>
  5. optional: <tt>cmake --build . --target check</tt>
  6. <tt>cmake --build . --target install</tt>

To enable Fortran bindings generation add `-DENABLE_FORTRAN=ON` to the `cmake` command line, and set the `FC` environment variable to the Fortran compiler you want to use.

## configuring and building libint library of version 2.5.0 and older

Prerequisites:
1. C++ compiler that supports the 2011 ISO C++ Standard (any recent compiler will do).
2. [GNU Make](https://www.gnu.org/software/make/)
3. (optional) [Eigen](http://eigen.tuxfamily.org/) library is necessary to compile additional validation tests. For thorough validation Libint uses two implementations of integral-direct Hartree-Fock (source located under <tt>tests/hartree-fock</tt>):
    - <tt>hartree-fock.cc</tt> is a minimal implementation primarily used for teaching purposes
    - <tt>hartree-fock++.cc</tt> is a complete shared-memory parallel implementation of Hartree-Fock up to forces (complete) and Hessians (minus the orbital response).
4. (optional) a Fortran 2003 compiler to enable Fortran bindings generation

Compilation of the generated library is straightforward:
  1. Unpack the library: <tt>tar -xvzf libint-2.x.y.tgz</tt>
  2. <tt>cd libint-2.x.y</tt>
  3. <tt>./configure --prefix=[installation prefix] CXX=[C++ compiler] CXXFLAGS=[C++ compiler flags]</tt>
  4. <tt>make</tt>
  5. optional: <tt>make check</tt>
  6. <tt>make install</tt>

To enable Fortran bindings generation add `--enable-fortran` to the configure command line, and set the `FC` environment variable to the Fortran compiler you want to use.

## optimization notes
To obtain peak performance it is <b>very important</b> to use the C++ compiler and compiler options that are appropriate for the given platform. It is impossible to provide specific recommendations for specific platforms. We recommend to use a vendor compiler (e.g., Intel) before trying clang++ and g++. In some situations, however, clang++ and g++ are known to outperform the x86 vendor compiler, so we recommend trying several compilers.

Other important configure flags are described in the next section.

-----------------------------------------------------------------------------
# libint library configure options

Besides the `--prefix` option and `CXX` and `CXXFLAGS` environment variables, the following configure options may be necessary/useful:

* <b>--with-real-type=TYPE</b> specifies the floating-point data type used by the library. The default value for this option is `double` (double-precision floating-point representation of a real number). By overriding the default it is possible to customize the library to use a lower-precision representation (which typically results in a performance boost) and/or to generate [SIMD](http://en.wikipedia.org/wiki/SIMD) vectorized code. <b>N.B. C++11 interface cannot be currently used with SIMD vectorized libraries!</b> The following values are valid:
    * `float` -- single-precision floating-point number;
    * `libint2::simd::VectorAVXDouble` -- vector of 4 packed doubles that can be used with [AVX](http://en.wikipedia.org/wiki/Advanced_Vector_Extensions) instructions available on reasonably-modern x86 hardware (starting with Intel Sandy Bridge and AMD Bulldozer microarchitectures, available in processors since 2011);
    * `libint2::simd::VectorSSEDouble` -- vector of 2 packed doubles that can be used with [SSE2](http://en.wikipedia.org/wiki/SSE2) instructions available on all x86 platforms, including those released before 2011;
    * `libint2::simd::VectorSSEFloat`  -- vector of 4 packed floats that can be used with [SSE](http://en.wikipedia.org/wiki/Streaming_SIMD_Extensions) instructions available on all x86 platforms, including those released before 2011;
    * `libint2::simd::VectorQPXDouble` -- vector of 4 packed doubles that can be used with QPX instructions available on recent PowerPC hardware (IBM Blue Gene/Q);
    * `libint2::simd::VectorFP2Double` -- vector of 2 packed doubles that can be used with FP2 (Double Hummer) instructions available on older PowerPC hardware (IBM Blue Gene/P).

With the exception of `float`, these are vector types implemented in Libint using compiler _intrinsics_, functions that translate directly into vector instructions. To use these vector types you may need to provide additional compiler flags that will enable support for vector instructions. For example, to enable support for AVX in Clang use the `-mavx` compiler flag. With Intel compiler use flag `-xHOST` to enable all vector instruction sets supported by the processor on which you are compiling.

**N.B.** It is also possible to use real vector types of [Agner Fog's vectorclass library](http://www.agner.org/optimize/#vectorclass), e.g. `Vec4d` and `Vec8f` for AVX. To use this library you need to add this to CPPFLAGS or CXXFLAGS: `-Ipath_to_vectorclass -DLIBINT2_HAVE_AGNER_VECTORCLASS` . On OS X we only succeeded in using this library with a recent GNU C++ compiler, not with Clang.

## on SIMD vectorization
SIMD vectorization is the crucial contributor to performance of a modern processor core. Libint code can typically hit up to 70% of FLOP peak on a scalar core, hence on a SIMD core divide that number by the vector length (4 for AVX in double precision). The situation is only going to get worse (accelerators already use 8- and 16-wide vector units, and future mainstream processors are likely to use 8-wide units also). Hence if your method spends significant portion of its time computing integrals start rewriting your code now.

Vectorization of Libint is work in progress. However, by switching to AVX we see a factor of 2-2.5 speedup of the integrals kernels compared to scalar performance, thus we are optimistic that it will be possible to attain 50% of peak on AVX hardware. It is clear that significant reorganization of the manner in which integrals are computed and digested is involved, but these costs are unavoidable.

-----------------------------------------------------------------------------
# using libint library

1. if you use C++11 or later (<b>strongly recommended</b>): read [this](https://github.com/evaleev/libint/wiki/using-modern-CPlusPlus--interface).
2. if you use pre-2011 C++, C, Fortran, or any other language, refer to the <a href="http://sourceforge.net/projects/libint/files/libint-for-beginners/progman.pdf/download">Libint Programmer's Manual</a> for (brief) information on how to use the library in your code.

-----------------------------------------------------------------------------
# platform-specific notes

## mac
* Apple clang++ and <a href="http://www.macports.org/">MacPorts</a> g++ (4.8) both work with -std=c++11 flag
* MacPorts gmp package works fine

## linux

-----------------------------------------------------------------------------
# program-specific notes

## mpqc4
* standard configuration: <tt>'--enable-generic-code' '--with-max-am=6' '--with-opt-am=3' '--enable-eri3=0' '--enable-eri2=0' '--enable-eri3-pure-sh' '--enable-eri2-pure-sh' '--enable-fma' '--disable-1body-property-derivs'</tt>
* configuration prior to Jan. 8, 2015: <tt>'--enable-eri=0' '--with-max-am=7' '--with-opt-am=4' '--disable-unrolling' '--enable-generic-code' '--enable-contracted-ints'</tt>

## gamess
* standard configuration: <tt>'--enable-eri=0' '--with-max-am=7' '--with-opt-am=4' '--disable-unrolling' '--enable-generic-code' '--enable-contracted-ints' '--with-cartgauss-ordering=gamess'</tt>

## orca
* a libint library (version 2.0.2) is embedded in ORCA
* standard configuration: <tt>'--enable-eri=2' '--enable-eri3=2' '--enable-eri2=2' '--with-max-am=7' '--with-opt-am=4' '--with-eri-max-am=7,4,3' '--with-eri-opt-am=4,3,2' '--disable-unrolling' '--enable-generic-code' '--enable-contracted-ints' '--with-cartgauss-ordering=orca' '--with-shell-set=orca' '--enable-eri3-pure-sh' '--enable-eri2-pure-sh'</tt>

## bagel
* standard configuration: <tt>'--with-max-am=4' '--with-eri3-max-am=6' '--with-eri2-max-am=6' '--enable-eri3=1' '-enable-eri=1' '--enable-eri2=1' '--disable-unrolling' '--enable-generic-code' '--enable-contracted-ints' '--with-cartgauss-ordering=bagel'</tt>
* if you want to use spherical Gaussians only add: <tt>'--enable-eri3-pure-sh' '--enable-eri2-pure-sh'</tt> (some tests may fail)
* It appears that on a Mac Libint and BAGEL must be either both static or both shared (2/3/2014)