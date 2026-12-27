# chess++
A small and efficient C++ chess library

## Building

The project builds with [Forge](https://github.com/bantunesfranco/forge-build)
(`cargo install forge-build`) and a C++23 compiler.

```sh
forge build                  # library and demo, debug profile
forge build -p release       # optimized for this machine's CPU
forge run                    # run the demo
forge test                   # build and run the tests
forge install --prefix DIR   # library, headers, demo and pkg-config file
```
