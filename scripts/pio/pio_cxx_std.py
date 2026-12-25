"""Set C++23 for project and library builds without changing the C dialect."""

Import = globals()["Import"]
Import("env")
globals()["env"].AppendUnique(CXXFLAGS=["-std=gnu++23"])
