# Regional development

The release uses a shared gameplay source and one temporary address header per build. No region-specific source copies are necessary.

## Adding a revision

1. Supply a pristine executable and its matching REL directory under `game/<region>/`.
2. Run `python build.py --region <region> --experimental --public`.
3. If a signature fails, inspect the original and target instructions with cf-decomp and LLVM. Do not substitute an assumed offset. Update the normalized signature or add a more discriminating independent reference.
4. Audit the native save, actor, message, audio, menu and creature object layouts. The signature resolver finds code and data addresses; it does not infer C object member layouts.
5. Test the build in the QC portal, starting with boot, player selection, HOME, native menu/dialogue locks and saving.

To regenerate the catalog from the original reference files:

```sh
python region.py --reference-dol game/RUUE01/main.dol --reference-rels game/RUUE01/rels.zip --pal-dol game/RUUP01/main.dol
```

Use the supplied original US Rev 0 executable with MD5 `3217a17c769c0e57787c27ecb6ac54bb`. PAL Rev 0 MD5 is `03353cb85d294627a619a1acae9a50ee`. These hashes identify inputs; they are not address maps. The runtime package never contains the original files. `native_seeds.py` is only the reference signature seed list; the target address comes from scanning `native_signatures.json`.

The scanner masks branch displacements and selected address-bearing immediates. It requires a unique candidate with sufficient matching instruction context. Global addresses come from matched SDA or lis/low-instruction references; the three BGM fields are members of the resolved native BGM manager. REL entry offsets are scanned in the executable section, and the action table is identified by its native member-function relocation sequence. Relative ABI field offsets, hardware addresses and the injected overlay base are not game executable addresses.

The existing English actor, audio and animation catalogs are reference metadata, not a guarantee that every region's data archives use identical indices. Do not treat a successful address scan as proof of runtime compatibility.
