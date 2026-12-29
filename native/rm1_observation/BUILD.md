# RM1 historical observation source

This is an unqualified source increment. No approved RM1 observation profile or
native library/profile pair exists. The hidden `reviewedProfile()` in `profile.cpp`
returns null. Neither build environment, peer admission nor owned test tables
can replace it. Both optimized callers retain a reference to this separately
compiled definition with link-time optimization disabled. This keeps the
dependencies visible even while the profile is absent.
`sh native/rm1_observation/build.sh --check-inputs` exits 78 before sourcing an SDK
or creating target output. It compiles only a small host preflight in an owned,
automatically retired temporary directory. It does not install or activate code.

## Remaining concrete inputs

The three private xochitl/Qt Core/libc copies are not a complete observation
profile. A separately reviewed source change must provide the exact profile
manifest digest, executable identity/size, matching Qt version, required provider
identities/sizes for Core, QML, Quick, GUI, Network and the C/C++ runtimes, and
actual required export/version/code and main/adapter eager-binding evidence.
Profile-shape checks only reject incomplete declarations; they do not establish
that an export list covers the real linked artifact's ABI-sensitive dependency
closure. That coverage needs independent review of the actual build and target.

The target build also needs an independently reviewed RM1 hard-float ARM SDK
environment, matching Qt development libraries/pkg-config metadata, native moc,
target C++ compiler and readelf. Set `QT_PROBE_SDK_ENV`,
`RSDK_RM1_PROFILE_MANIFEST` and a nonexistent `RSDK_NATIVE_OUTPUT` only after those
inputs/profile have been selected. A compiler target or RM2 sysroot alone does
not supply the missing evidence. No toolchain download or device operation is
part of this source increment.

## Code and runtime boundary

The RM1 build compiles only admission, bootstrap, the selector and the existing observation
Epoch moc. It reuses the historical Reader/order/capture helpers unchanged, through
the private shared dispatcher. It does not compile/link mutation executors,
worker ownership, creation bridge, insertion hooks or Dobby. Required Qt/runtime
libraries are dynamically linked; proprietary libraries are never bundled.
`audit_elf.py` checks the emitted report's architecture, eager binding, NODELETE,
required Qt dependencies and forbidden symbols/dependencies. This is an artifact
boundary check, not native qualification or complete ABI verification.

The real verifier retains the existing exact loader's bounded file/ELF/mapping/
mapped-code/provider/export/slot checks without its hook installation or private
owner pin tables. It requires pre-main application absence, exact claimed
runtime correspondence, actual stable adapter mapping, eager binding/NODELETE
and unchanged retained directory. An immutable process-resident Admission is
issued only there; it rechecks process incarnation/directory during requests.
The current missing profile refuses before any of those paths can admit work.

Bootstrap reuses one-use Activation, consumed marker retention, actual artifact
hashing, inherited injection-environment clearing and queued GUI startup. The
only exposed commands are historical Observe, presence reconciliation and the
existing source/visual captures. These cannot grant navigation, write authority
or a live PageObservation. A refused/uncertain mutation is never cleared by an
observation. Bootstrap failure exits119; observation-only does not imply harmless
payload loading. No automatic boot installation, retry, unload or normal restart.

RM2 keeps its original Facilities gate and delegates the same commands to shared
mechanics. Its approved manifests/pins/build recipe are untouched. Source
extraction may change a rebuilt RM2 binary; do not replace the approved pair or
silently update digests. Root must review any resulting RM2 artifact change.

## Validation

Run `python3 -B native/rm1_observation/build_contract_test.py -v` for existing-host
compiler seal/profile-shape controls, real host-ELF forbidden-dependency checks
and refusal before an SDK script/output can be touched. These fixtures cannot
issue an Admission and provide no target facts.

With an existing Qt toolchain, run `native/resident/read_only_dispatch_test.sh`
with a fresh `READ_ONLY_DISPATCH_TEST_OUTPUT` to exercise real socket rejection
without original RM2 Facilities and rejection of null RM1 admission. It also
checks that arbitrary callers cannot construct the shared dispatcher. Optional
`QT_PROBE_SDK_ENV` uses the existing SDK moc/compiler and QEMU for these owned
models, as the existing runners do; it supplies no actual RM1 evidence. This
runner checks for Qt before creating output; a missing Qt dependency is not a
test pass.

With an existing matching Qt toolchain, run the existing `order_observation_test.sh`
and `reader_source_capture_test.sh`/`reader_identity_capture_test.sh`,
and resident activation/endpoint/loaded-artifact controls into fresh owned output.
The shared header is production-compiled by the existing order runner; its
existing reply tests retain the RM2-qualified name through an alias. These checks
are still host/model evidence, not RM1 runtime proof. Actual target compilation,
provider/startup/Reader/metatype/capture/recovery qualification and all nine native
acceptance tasks remain open. Native's REM-61 observer/callback/recorder paths are
unchanged and are not a second investigation in this lane.

## Typed binding implementation and remaining limits

RM1-only metadata now separates an exact provider definition from each consumer
site. The bounded passive ELF parser checks GNU definition/requirement versions,
raw version indices including hidden bits, dynsym type/binding/visibility/value/
size, dynamic-table/section/file-range correspondence and exact relocation sites.
Only reviewed global/default FUNC and OBJECT definitions and zero-addend
GLOB_DAT/JUMP_SLOT sites are represented. It is not a general dynamic loader.

Function slots compare the full callable pointer; code ranges use the untagged
address, exact size and ARM/Thumb alignment. Data checks use unmasked storage
addresses and exact readable non-executable mapping coverage, distinguishing
file bytes, last-page zero fill and anonymous BSS. Mutable/relocated object values
are not file-byte identity pins. The original file/hash/size/phdr/code/stability,
pre-main, Activation, endpoint and GUI/lifetime checks remain mandatory.

Main COPY bindings explicitly refuse before provider inference: actual loaded
copy-source scope is not proved. There is no ET_EXEC-provider exception, fake
provenance, new dlopen or production profile. The selected optimized observation
diagnostic also exposed external ABS32 sites, local initial-exec TLS relocations
and weak CRT imports. The finite follow-up accepts only observed provider ABS32
FUNC A0, OBJECT A0, and A8 for the two exact 44-byte CXXABI_1.3 type-info vtables.
It pins the original file word and checks the entire live word against checked
provider-base/definition/addend arithmetic, retaining ARM/Thumb state and full
definition/storage extent. Each four-byte place must be aligned, uniquely
file-backed, readable and non-executable, including against partial or zero-fill
competing mappings. No live-word-derived addend is accepted.

Separate artifact-self pins admit only exact own-image defined WEAK/default raw
versym1 FUNC/OBJECT sites with A0; no provider placeholder or version string is
invented. Exact own-image comparison refuses preemption to a different image;
default visibility alone does not prove nonpreemption. TLS/IFUNC/unique definitions and same-name competing consumer versions remain
outside this increment; relevant unreviewed sites refuse. These gaps prevent claiming a complete profile
or final adapter closure. The existing eight provider roles are not a completeness
proof for emitted DT_NEEDED/transitive dependencies.

The separately selected diagnostic excluded bootstrap and kept admission closed;
its retained wrapper proves only that observation code survived optimization.
It was never loaded/emulated/installed. Production build.sh still exits78 before
SDK sourcing/output creation. A final artifact must be reconciled separately.

`python3 -B native/rm1_observation/build_contract_test.py -v` includes the typed
pointer, real owned low-address mapped-slot/data/backing and profile-refusal
controls without Qt. On a host unable to allocate low mappings that control is
explicitly skipped, not reported as a native pass. Optional emitted-file controls
need an explicitly selected matching SDK and a fresh output:

```sh
QT_PROBE_SDK_ENV=/selected/rm1/environment \
RSDK_BINDING_FIXTURE_OUTPUT=/fresh/owned/fixtures \
sh native/rm1_observation/binding_fixtures.sh
RSDK_BINDING_FIXTURE_DIR=/fresh/owned/fixtures \
python3 -B native/rm1_observation/build_contract_test.py -v
```

The fixture script emits owned ARM/Thumb provider, consumer and COPY executable
files for passive parser controls; it never executes/loads them. Optional
RSDK_BINDING_DIAGNOSTIC and RSDK_BINDING_LIBC add passive checks of the selected
observation diagnostic and already-held libc. Keep their hashes/provenance;
none can issue Admission. These are metadata/range/slot mechanics tests, not
actual loader relocation, pre-main startup, live Reader/capture or tablet tests.

The selected OptionalCrtNull follow-up covers exactly three undefined weak/default
NOTYPE value0/size0 imports: _ITM_registerTMCloneTable and
_ITM_deregisterTMCloneTable each GLOB_DAT, and __gmon_start__ GLOB_DAT/JUMP_SLOT.
It has no provider/version placeholder, lookup or call. If present, all three
names/four sites are required, with cross-domain name/site collisions refused.
Existing eager NOW/NODELETE, full file/table/mapping and stable-source admission
remain mandatory. Every actual slot must be zero, including the PLT word. Its
file initializer may be nonzero and is not live zero evidence; any live provider
address/lazy stub refuses. Current zero is not retroactive constructor safety.

The 5.8.203 kit emits raw symbol version index 1 for all three imports.
The 6.0.112 kit emits 0. Each optional record defaults to 1 and an explicit
selection of 0 is required on every record for the newer form. All four
sites and the corresponding entries in the required version table must
match. A missing table, hidden bit or mixture of indices fails verification.
The check cannot select its own expectation from the inspected artifact.
The provider and artifact-self domains keep their existing version rules.

Owned emitted-file metadata/site mutations and actual host mapped words exercise
zero acceptance and nonzero/lazy refusal without loading ARM code. All native
startup/provider/runtime qualification and TLS/dependency closure remain open.

When checking fixture files from the 6.0.112 RM1 kit, set
`RSDK_BINDING_CRT_VERSYM=0` alongside `RSDK_BINDING_FIXTURE_DIR` on the
host test command. For 5.8.203 use `1` or leave the variable unset. This
selects the expected value for the test only. No environment setting can
select a native profile.

## Strong calls to weak runtime functions

The 6.0.112 startup objects reference 24 versioned functions whose matching
runtime exports are weak. `profile.h` enumerates the exact names, versions
and roles. Each import must be a strong, undefined, default-visible function
with zero value and size. Require one adapter jump slot and at most one
corresponding main slot, with no competing name or relocation at that word.
Match the consumer's version requirement to its runtime filename and check
the provider's own default version independently. Preserve the exact callable
address, including ARM/Thumb state. This rule cannot accept a weak import,
an optional null, a TLS reference or a function of unknown size.

The no-argument host suite includes passive ELF32 table controls. The
[evidence matrix](../../openspec/changes/qualify-rm1-logical-navigation/profile-evidence-matrix.md)
separates optimized object inspection and live bindings in an isolated
companion from the outstanding production and editor requirements.

## Reader thread storage

The RM1 adapter must retain its local symbol and string tables. Stripping
them removes the names required for the seven Reader guard records. The
check accepts only an eight-byte zero-initialized initial-exec block with
one protected TPOFF32 word per record. The relative relocation prefix must
cover only symbol-free relative entries. Packed relocations, external TLS
and competing writes are outside this format and refuse admission.

The exact file, loader module and block, main thread, resolved words and
actual field addresses must agree. A subsequent call on another thread
cannot inherit the admission. This check never clears guard state. The
host fixture exercises passive metadata and address matching. The
[physical trial](../../openspec/changes/qualify-rm1-logical-navigation/profile-evidence-matrix.md#reader-thread-storage-on-32910)
used the same parser and address checks in a standalone ARM program.
No stock adapter was built or loaded. Final startup and provider closure,
current page authority and activation recovery remain open.
