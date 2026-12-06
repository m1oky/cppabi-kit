[English](README.md) | [Русский](README.RU.md)

# cppabi-kit

`cppabi-kit` is a standalone C++20 library with no external dependencies (standard library and CMake only) for compiler backends and FFI generators implementing `extern "C++"` and `export "C++"` code generation on x86-64.

## 1. Purpose

Compilers targeting native C++ interoperability need deterministic symbol names, object layouts, vtable/vbtable layouts, register/stack call lowering, `this`-adjusting thunks, and RTTI descriptors without embedding Clang or LLVM AST libraries. `cppabi-kit` models C++ types, records, inheritance hierarchies, templates, and function/method signatures through a small AST (`cppabi::Type`, `cppabi::RecordDecl`, `cppabi::MethodDecl`, `cppabi::FunctionDecl`) and computes ABI artifacts for Itanium/System V AMD64, MSVC x64, and MinGW x64 targets.

## 2. Supported Targets and Standards

| `TargetAbi` | Data Model | Record & VTable Layout | Name Mangling | Calling Convention |
| --- | --- | --- | --- | --- |
| `TargetAbi::ItaniumX64` | `DataModel::LP64` (`long` = 8B) | `LayoutKind::Itanium` (tail-padding reuse on non-POD, 2+ prefix metadata slots before address point) | Itanium C++ ABI (`_Z...`, `N...E`, `S_`/`S0_`) | `CallingConvKind::SysVAMD64` (`RDI`, `RSI`, `RDX`, `RCX`, `R8`, `R9`; `XMM0`..`XMM7`; `sret` before `this`) |
| `TargetAbi::MsvcX64` | `DataModel::LLP64` (`long` = 4B) | `LayoutKind::Msvc` (no tail-padding reuse, `vbptr`/`vbtable`, `vtordisp`, scalar deleting dtor slot) | MSVC x64 ABI (`?...`, `0..9` name/type backreferences) | `CallingConvKind::Win64Msvc` (`RCX`/`XMM0`..`R9`/`XMM3`, 32-byte shadow space, `this` before `sret`, member struct return via `sret`) |
| `TargetAbi::MinGWX64` | `DataModel::LLP64` (`long` = 4B) | `LayoutKind::Itanium` | Itanium C++ ABI (`_Z...` with `x`/`y` for 64-bit `i64`/`u64`/`usize`) | `CallingConvKind::Win64MinGW` (Win64 positional registers + 32-byte shadow space, `this` before `sret`, Itanium triviality rules) |

## 3. Capabilities (v2)

- **Class and Struct Layout (`ClassLayout`)**:
  - Byte offsets (`FieldLayout::offset`), size, alignment, Empty Base Optimization (EBO), `vptr` placement at offset `0` (including polymorphic classes deriving from non-polymorphic bases), and union layout.
  - Difference in `data_size` tail-padding reuse between Itanium (`dsize` reused for non-POD-for-layout bases) and MSVC (`nvsize` aligned before derived fields).
- **Single, Multiple, and Virtual Inheritance**:
  - Direct and virtual base lists via `BaseSpecifier` (`RecordDecl::bases` / `add_base`), `BaseLayout` offsets, and deduplicated virtual bases placed after `non_virtual_size`.
  - Secondary vtables (`SecondaryVTableLayout`), Itanium `vbase_offsets` and `vcall_offsets`, MSVC `vbptr` and `VBTableLayout` (`??_8...`) with `vtordisp`, `this_adjustment` deltas, and `ThunkDescriptor` generation via `AbiContext::collect_thunks` (`_ZTh...`, `_ZTv...`, `W...`, `$4...`).
- **Name Mangling (Itanium and MSVC)**:
  - Itanium C++ ABI (`_Z...`): nested names `N...E`, `std::` shorthand `St`, CV/ref qualifiers, constructors (`C1`/`C2`), destructors (`D0`/`D1`/`D2`), base-36 substitutions (`S_`, `S0_`, ..., `S10_`), template specializations (`I...E`, `L<type><val>E`, `XadL_Z...EE`, template prefix substitutions), and operator codes (`nw`, `na`, `dl`, `da`, `aS`, `pl`, `mi`, `ml`, `dv`, `eq`, `ne`, `lt`, `le`, `gt`, `ge`, `cl`, `ix`, `pt`, `de`, `ad`, `cv<type>`).
  - MSVC x64 ABI (`?...`): reverse scopes, separate 10-slot name and type backreference tables (`0`..`9`, excluding return type from type backreferences), access/virtual/static/CV/ref qualifiers (`QEAA`, `QEBA`, `UEAA`, `SA`, ...), `??0`, `??1`, `??_G`, `??_7`, `??_8`, templates (`?$Name@...@`), and operators (`??2`, `??3`, `??_U`, `??_V`, `??4`, `??H`, `??G`, `??D`, `??K`, `??8`, `??9`, `??M`, `??N`, `??O`, `??P`, `??R`, `??A`, `??C`, `??I`, `??B`).
- **Calling Conventions and Return Classification**:
  - System V AMD64 eightbyte classification (`INTEGER`, `SSE`, `NO_CLASS` empty structs) supporting 9..16-byte split register passing/return (`DirectSplitRegisters`) and indirect passing for non-trivial structs (`IndirectByPointer`).
  - Win64 positional register slots (`RCX`/`XMM0`..`R9`/`XMM3`), 32-byte shadow space, stack spill offsets (`32 + 8*k`), and exact `sret` rules distinguishing 8-byte POD structs from structs with destructors or non-trivial copy/move constructors, as well as MSVC non-static member struct returns via `sret`.
- **RTTI and Exception Metadata (`RttiLayout`)**:
  - Itanium `_ZTI<type>`, `_ZTS<type>`, `_ZTV<type>` and layouts for `abi::__class_type_info` (16B), `abi::__si_class_type_info` (24B), `abi::__vmi_class_type_info` (`24 + 16*N` bytes, `vmi_flags`, `ItaniumVmiBaseInfo::offset_flags`), fundamental, and pointer type infos.
  - MSVC `??_R0` (`RTTITypeDescriptor`), `??_R2` (`RTTIBaseClassArray`), `??_R3` (`RTTIClassHierarchyDescriptor`), and `??_R4` (`RTTICompleteObjectLocator`, 24B).

## 4. Repository Structure

```text
.
├── CMakeLists.txt
├── LICENSE
├── README.md
├── README.RU.md
├── include/
│   └── cppabi/
│       ├── abi.hpp             # AbiContext facade, LoweredFunction, LoweredVirtualCall, ThunkDescriptor
│       ├── calling_conv.hpp    # Register enum, ArgLocation, ReturnLocation, CallAbiInfo, compute_call_abi
│       ├── itanium_mangler.hpp # ItaniumMangler (_Z..., _ZTh, _ZTv, _ZTV, _ZTI, _ZTS)
│       ├── layout.hpp          # ClassLayout, VTableLayout, SecondaryVTableLayout, VBTableLayout, RttiLayout
│       ├── msvc_mangler.hpp    # MsvcMangler (?..., ??_7, ??_8, ??_R0..??_R4, adjustor thunks)
│       └── types.hpp           # AST types: Type, TemplateArg, OperatorKind, BaseSpecifier, RecordDecl, MethodDecl, FunctionDecl
├── src/
│   ├── calling_conv.cpp        # SysV AMD64 and Win64 (MSVC / MinGW) argument and sret lowering
│   ├── itanium_mangler.cpp     # Itanium C++ ABI name mangler and substitution engine
│   ├── layout.cpp              # Single/MI/virtual record layout, vtable/vbtable, and RTTI layout calculation
│   └── msvc_mangler.cpp        # MSVC x64 name mangler and backreference engine
└── tests/
    └── test_abi.cpp            # Standalone C++20 unit tests (assert-based, 11 test groups)
```

## 5. Building and Compiler Integration

### CMake `add_subdirectory`

```cmake
add_subdirectory(third_party/cppabi-kit)
target_link_libraries(my_compiler PRIVATE cppabi::kit)
```

Available CMake options:
- `CPPABI_BUILD_TESTS` (default `ON`): builds the `cppabi_tests` test executable.
- `CPPABI_WARNINGS_AS_ERRORS` (default `ON`): enables `-Wall -Wextra -Wpedantic -Werror` on GCC/Clang and `/W4 /WX` on MSVC.

### Direct Compilation Without CMake

```bash
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror -Iinclude \
    src/*.cpp my_compiler_codegen.cpp -o my_compiler
```

### Building and Running Tests

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure -V
```

## 6. Codegen Usage Example

```cpp
#include "cppabi/abi.hpp"

#include <iostream>

int main() {
    using namespace cppabi;

    auto base = RecordDecl::create("Widget", RecordKind::Class, make_namespaces({"ui"}));
    base->add_field("id", Type::i32());

    MethodDecl dtor("~Widget", FunctionKind::Destructor);
    dtor.is_virtual = true;
    base->add_method(dtor);

    MethodDecl draw("draw", FunctionKind::Member, Type::i32(), {Type::i32()}, CvQualifiers{true, false});
    draw.is_virtual = true;
    base->add_method(draw);

    const FunctionDecl draw_fn = FunctionDecl::from_method(base, draw);

    for (TargetAbi target : {TargetAbi::ItaniumX64, TargetAbi::MsvcX64}) {
        AbiContext abi(target);
        const ClassLayout cls = abi.layout_class(*base);
        const LoweredFunction lowered = abi.lower_function(draw_fn);
        const RttiLayout rtti = abi.rtti_layout(*base);

        std::cout << (target == TargetAbi::ItaniumX64 ? "[ItaniumX64]" : "[MsvcX64]") << '\n';
        std::cout << "  sizeof=" << cls.size << " align=" << cls.alignment
                  << " vptr_offset=" << cls.vptr_offset
                  << " field(id)_offset=" << cls.fields[0].offset << '\n';
        std::cout << "  symbol=" << lowered.mangled_name
                  << " rtti=" << rtti.rtti_symbol
                  << " vtable=" << cls.vtable.vtable_symbol << '\n';
        for (const ArgLocation& arg : lowered.call_abi.args) {
            std::cout << "  arg[" << arg.name << "] reg="
                      << (arg.registers.empty() ? "stack" : std::string(register_name(arg.registers[0])))
                      << '\n';
        }
    }
    return 0;
}
```

## 7. Scope and Limitations

The following areas are outside the scope of the current version:
- Mangling of arbitrary SFINAE or dependent expressions (`decltype(...)`, arbitrary expression trees beyond integer and address-of-global non-type template arguments).
- Generation of DWARF `.eh_frame`/LSDA tables or Windows x64 SEH `.pdata`/`.xdata` unwind metadata.
- Non-x86-64 architectures (ARM64/AArch64, x86 32-bit `thiscall`/`stdcall`).
- Pointer-to-member data/function object representations (`void (T::*)()`) and Objective-C++ / CUDA ABI extensions.

## 8. License

Distributed under the [MIT License](LICENSE).
