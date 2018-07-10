# Managing Travis Builds

## Basic Facts
* Travis CI configuration is in file `.travis.yml`, and build script is `bin/travisci-build-linux.sh`. Only Linux builds are currently supported.
* In-compiler library validation uses Boost.Container's `small_vector` for optimized `libint2::Shell` implementation. Exported library validation uses `std::vector`.

# Debugging Travis-CI jobs

## Local debugging
This method requires Docker installed on your local machine. This also assumes that you start at the top of the TiledArray source tree.
1. Create a Travis-CI 'Trusty' docker image: `cd bin; ./docker-travis-build.sh`
2. Run a container using the newly created image: `docker run -it libint-travis-debug bash -l`
3. `cd /home/travis/_build`
4. Configure the job to use the appropriate compiler, compiler version, and debug/release build type:
  * `export BUILD_TYPE=B`, where `B` is `Debug` or `Release`.
  * If want to use GNU C++ compiler (gcc):
    * `export GCC_VERSION=VVV` where `VVV` should be the GCC version to be used. The currently valid values are `5`, `6`, `7`, and `8`.
    * `export CXX=g++`
  * If want to use Clang 6.0 C++ compiler (clang++):
    * `export GCC_VERSION=8`
    * `export CXX=clang++`
5. Run CI tests: `./build.sh`

### Notes
* According to [Travis-CI docs](https://docs.travis-ci.com/user/reference/overview/) you want to configure your Docker to run containers with 2 cores and 4 GB of RAM to best match the production environment.
* If you plan to use this container multiple times it might make sense to take a snapshot at this point to avoid having to recompile the prerequisites each and every time. Store it as a separate image, e.g. `docker commit container_id libint-travis-debug:clang-debug`, where `container_id` can be found in the output of `docker ps`. Next time to start debugging you will need to pull updates to the Libint source (do `cd /home/travis/build/evaleev/libint && git pull`), then execute step 2 with the new image name, execute step 3, and go directly to step 6.
* To install `gdb` execute `apt-get update && apt-get install gdb`. Also, it appears that to be able to attach `gdb` or any other debugger to a running process you must run the Docker container in privileged mode as `docker run --privileged -it libint-travis-debug:clang-debug bash -l`.
