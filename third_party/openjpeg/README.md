# openjpeg

The library of OpenJPEG (JPEG 2000), commit 8314119b (5 September 2026):
https://github.com/uclouvain/openjpeg, `src/lib/openjp2`.

License: BSD, 2 clauses (LICENSE).

It is not the release 2.5.4 but the state after it, because that contains the
fix for a heap overflow while reading a file (`opj_j2k_read_sod`). Since July 2026
the project calls itself unmaintained; look for security fixes elsewhere too
when updating.

- `src/opj_config.h`, `src/opj_config_private.h`: written by hand, OpenJPEG
  generates them with CMake.
- Left out: JPIP, the programs, the generators of the tables, the tests.
- Everything else: unchanged.

The files come from the air. Only `src/app/sstv_image.cpp` uses the library; it
checks picture size, tiles and components before the library sees a file.
