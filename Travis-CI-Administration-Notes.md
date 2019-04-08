# Managing Travis Builds

## Basic Facts
* Travis CI configuration is in file `.travis.yml`, and build script is `bin/travisci-build-linux.sh`. Only Linux builds are currently supported.
* In-compiler library validation uses Boost.Container's `small_vector` for optimized `libint2::Shell` implementation. Exported library validation uses `std::vector`.

# Debugging Travis-CI jobs

## Local debugging
see [Travis-CI Docker container notes](https://github.com/evaleev/libint/blob/master/bin/docker.md).

### Notes
* According to [Travis-CI docs](https://docs.travis-ci.com/user/reference/overview/) you want to configure your Docker to run containers with 2 cores and 4 GB of RAM to best match the production environment.
* If you plan to use this container multiple times it might make sense to take a snapshot at this point to avoid having to recompile the prerequisites each and every time. Store it as a separate image, e.g. `docker commit container_id libint-travis-debug:clang-debug`, where `container_id` can be found in the output of `docker ps`. Next time to start debugging you will need to pull updates to the Libint source (do `cd /home/travis/build/evaleev/libint && git pull`), then execute step 2 with the new image name, execute step 3, and go directly to step 6.
