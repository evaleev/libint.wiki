/*
 *  Copyright (C) 2004-2024 Edward F. Valeev
 *
 *  This file is part of Libint.
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see http://www.gnu.org/licenses/.
 *
 */

#include <libint2.hpp>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace std;
using namespace libint2;

int main(int argc, char* argv[]) {
  libint2::initialize();  // safe to use libint now

  string xyzfilename = "./h2o.xyz";  // see XYZ format description at
  // http://en.wikipedia.org/wiki/XYZ_file_format
  ifstream input_file(xyzfilename);
  vector<Atom> atoms = read_dotxyz(input_file);

  BasisSet obs("cc-pVDZ", atoms);
  std::copy(begin(obs), end(obs),
            std::ostream_iterator<Shell>(std::cout, "\n"));

  {
    BasisSet obs("cc-pVDZ", atoms);

    stable_sort(begin(obs), end(obs), [](const Shell& a, const Shell& b) {
      return a.contr[0].l < b.contr[0].l;
    });

    std::copy(begin(obs), end(obs),
              std::ostream_iterator<Shell>(std::cout, "\n"));
  }

  {
    BasisSet obs("cc-pVTZ", atoms);
    for (auto& shell : obs)  // NB range-based for
      for (auto& contraction : shell.contr)
        if (contraction.l == 2) contraction.pure = false;
  }

  {
    BasisSet obs("cc-pVTZ", atoms);
    obs.set_pure(false);
  }

  Engine s_engine(
      Operator::overlap,  // will compute overlap ints
      obs.max_nprim(),  // max # of primitives in shells this engine will accept
      obs.max_l()  // max angular momentum of shells this engine will accept
  );

  {
    // this engine will compute nuclear attraction ints
    // by default there are no charges
    Engine v_engine(Operator::nuclear, obs.max_nprim(), obs.max_l());
    v_engine.set_params(
        make_point_charges(atoms));  // convert `atoms` to point charges
    // classical charges in QM/MM need extra work
  }

  Engine mu_engine(
      Operator::emultipole1,  // will compute overlap + electric dipole moments
      obs.max_nprim(), obs.max_l());
  mu_engine.set_params(array<double, 3>{
      2.0, 3.0, 4.0});  // use x=2,y=3,z=4 as the multipole origin

  { Engine eri_engine(Operator::coulomb, obs.max_nprim(), obs.max_l()); }

  {
    vector<pair<double, double>> cgtg_params{
        {0.2, 0.1}, {0.4, -0.3}, {0.6, 0.5}};
    Engine cgtg_engine(Operator::cgtg, obs.max_nprim(), obs.max_l());
    cgtg_engine.set_params(cgtg_params);
    // an alternative is to provide operator params to ctor directly
    // but all ctor arguments preceeding params must be given explicitly:
    Engine cgtg_engine2(Operator::cgtg, obs.max_nprim(), obs.max_l(),
                        0,  // regular ints, i.e. not derivs
                        numeric_limits<double>::epsilon(),  // precision
                        cgtg_params);

    Engine cgtg_coulomb_engine(Operator::cgtg_x_coulomb, obs.max_nprim(),
                               obs.max_l());
    cgtg_coulomb_engine.set_params(cgtg_params);
  }

  auto shell2bf = obs.shell2bf();  // maps shell index to basis function index
                                   // shell2bf[0] = index of the first basis
                                   // function in shell 0 shell2bf[1] = index of
                                   // the first basis function in shell 1
                                   // ...
  {
    const auto& buf_vec =
        s_engine.results();  // will point to computed shell sets
                             // const auto& is very important!

    for (auto s1 = 0; s1 != obs.size(); ++s1) {
      for (auto s2 = 0; s2 != obs.size(); ++s2) {
        cout << "compute shell set {" << s1 << "," << s2 << "} ... ";
        s_engine.compute(obs[s1], obs[s2]);
        cout << "done" << endl;
        const auto* ints_shellset =
            buf_vec[0];  // location of the computed integrals
        if (ints_shellset == nullptr)
          continue;  // nullptr returned if the entire shell-set was screened
                     // out

        auto bf1 = shell2bf[s1];   // first basis function in first shell
        auto n1 = obs[s1].size();  // number of basis functions in first shell
        auto bf2 = shell2bf[s2];   // first basis function in second shell
        auto n2 = obs[s2].size();  // number of basis functions in second shell

        // integrals are packed into ints_shellset in row-major (C) form
        // this iterates over integrals in this order
        for (auto f1 = 0; f1 != n1; ++f1)
          for (auto f2 = 0; f2 != n2; ++f2)
            cout << "  " << bf1 + f1 << " " << bf2 + f2 << " "
                 << ints_shellset[f1 * n2 + f2] << endl;
      }
    }
  }

  {
    const auto& buf_vec =
        mu_engine.results();  // will point to computed shell sets
                              // const auto& is very important!
    for (auto s1 = 0; s1 != obs.size(); ++s1) {
      for (auto s2 = 0; s2 != obs.size(); ++s2) {
        cout << "compute shell set {" << s1 << "," << s2 << "} ... ";
        mu_engine.compute(obs[s1], obs[s2]);
        cout << "done" << endl;

        auto bf1 = shell2bf[s1];   // first basis function in first shell
        auto n1 = obs[s1].size();  // number of basis functions in first shell
        auto bf2 = shell2bf[s2];   // first basis function in second shell
        auto n2 = obs[s2].size();  // number of basis functions in second shell

        auto s_shellset = buf_vec[0];  // skipped nullptr check for simplicity
        auto mu_x_shellset = buf_vec[1];
        auto mu_y_shellset = buf_vec[2];
        auto mu_z_shellset = buf_vec[3];
        cout << "e.g. z dipole integrals:" << endl;
        for (auto f1 = 0; f1 != n1; ++f1)
          for (auto f2 = 0; f2 != n2; ++f2)
            cout << "  " << bf1 + f1 << " " << bf2 + f2 << " "
                 << mu_z_shellset[f1 * n2 + f2] << endl;
      }
    }
  }

  {
    Engine eri3_engine(Operator::coulomb, obs.max_nprim(), obs.max_l(), 0,
                       std::numeric_limits<real_t>::epsilon(),
                       operator_traits<Operator::coulomb>::default_params(),
                       BraKet::xs_xx);
    eri3_engine.compute(obs[0], obs[1], obs[2]);
  }
  {
    Engine eri2_engine(Operator::coulomb, obs.max_nprim(), obs.max_l());
    eri2_engine.set_braket(BraKet::xs_xs);
  }

  libint2::finalize();  // do not use libint after this

  // can repeat the libint2::initialize() ... finalize() cycle as many times
  // as
  // necessary

  return 0;
}
