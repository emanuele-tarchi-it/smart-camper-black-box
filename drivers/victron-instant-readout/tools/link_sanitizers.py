# PlatformIO passa i controlli di memoria al compilatore ma non al linker.
Import("env")  # noqa: F821
env.Append(LINKFLAGS=["-fsanitize=address,undefined"])  # noqa: F821
