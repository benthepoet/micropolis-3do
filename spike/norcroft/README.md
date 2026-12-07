# Norcroft compile spike (M0a)

`probe.sh` compiles the pinned original sim sources with the devkit's
Norcroft ARM C and the devkit's release flags, and reports each file's
errors and warnings. Logs and objects go to `build/norcroft-probe/`.

```sh
container/run.sh spike/norcroft/probe.sh            # all 27 files
container/run.sh spike/norcroft/probe.sh s_sim rand # some files
```

`shim/` holds stand-ins for the POSIX, X11 and Tcl/Tk headers `sim.h`
includes, which don't exist on the 3DO. They declare only what the sources
name, with values copied from the upstream headers where values matter.
They are spike code: not part of `core/`, and not a pattern for it.

Results are in `docs/M0A_NORCROFT.md`.
