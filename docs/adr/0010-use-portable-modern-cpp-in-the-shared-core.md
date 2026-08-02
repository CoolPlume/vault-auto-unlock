# Use portable modern C++ in the shared Core

The shared Application Core will use the newest standard-library and language features verified on both the supported MSVC and AppleClang toolchains, with portable C++23 as its baseline. Platform adapters may use newer compiler or operating-system capabilities, but draft C++26 features enter the shared Core only after both toolchains compile and test them; novelty alone is not a reason to add an abstraction.
