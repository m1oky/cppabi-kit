[English](README.md) | [Русский](README.RU.md)

# cppabi-kit

`cppabi-kit` — автономная библиотека на C++20 без внешних зависимостей (только стандартная библиотека C++20 и CMake) для бэкендов компиляторов и генераторов FFI, реализующих кодогенерацию `extern "C++"` и `export "C++"` под x86-64.

## 1. Назначение библиотеки

Компиляторам, которым требуется нативная совместимость с C++, нужны детерминированные замангленные имена символов, раскладка объектов в памяти, таблицы `vtable`/`vbtable`, расчёт регистров и стековых слотов вызова, корректирующие переходники (`this`-adjusting thunks) и метаданные RTTI без встраивания AST Clang или LLVM. `cppabi-kit` описывает типы C++, записи, иерархии наследования, шаблоны и сигнатуры функций/методов через компактный AST (`cppabi::Type`, `cppabi::RecordDecl`, `cppabi::MethodDecl`, `cppabi::FunctionDecl`) и рассчитывает параметры ABI для таргетов Itanium/System V AMD64, MSVC x64 и MinGW x64.

## 2. Поддерживаемые таргеты и стандарты

| `TargetAbi` | Модель данных | Раскладка классов и `vtable` | Манглинг имён | Соглашение о вызовах |
| --- | --- | --- | --- | --- |
| `TargetAbi::ItaniumX64` | `DataModel::LP64` (`long` = 8 Б) | `LayoutKind::Itanium` (переиспользование `tail padding` для не-POD, префикс метаданных из 2+ слотов перед точкой входа `vptr`) | Itanium C++ ABI (`_Z...`, `N...E`, `S_`/`S0_`) | `CallingConvKind::SysVAMD64` (`RDI`, `RSI`, `RDX`, `RCX`, `R8`, `R9`; `XMM0`..`XMM7`; `sret` перед `this`) |
| `TargetAbi::MsvcX64` | `DataModel::LLP64` (`long` = 4 Б) | `LayoutKind::Msvc` (без переиспользования `tail padding`, `vbptr`/`vbtable`, `vtordisp`, слот `scalar deleting destructor`) | MSVC x64 ABI (`?...`, таблицы backreferences `0..9` для имён и типов) | `CallingConvKind::Win64Msvc` (`RCX`/`XMM0`..`R9`/`XMM3`, 32 Б `shadow space`, `this` перед `sret`, возврат структур из методов через `sret`) |
| `TargetAbi::MinGWX64` | `DataModel::LLP64` (`long` = 4 Б) | `LayoutKind::Itanium` | Itanium C++ ABI (`_Z...` с `x`/`y` для 64-битных `i64`/`u64`/`usize`) | `CallingConvKind::Win64MinGW` (позиционные регистры Win64 + 32 Б `shadow space`, `this` перед `sret`, правила тривиальности Itanium) |

## 3. Возможности v2

- **Раскладка классов и структур (`ClassLayout`)**:
  - Смещения полей (`FieldLayout::offset`), итоговый размер, выравнивание, Empty Base Optimization (EBO), размещение `vptr` по смещению `0` (включая полиморфных наследников от неполиморфного базового класса) и раскладка `union`.
  - Различие в переиспользовании `tail padding` через `data_size`: в Itanium не-POD базовые классы допускают размещение полей наследника в хвостовом выравнивании, в MSVC `non_virtual_size` выравнивается до начала полей наследника.
- **Одиночное, множественное и виртуальное наследование**:
  - Список базовых классов `BaseSpecifier` (`RecordDecl::bases` / `add_base` с флагом `is_virtual`), смещения `BaseLayout` и дедуплицированные виртуальные базы после `non_virtual_size`.
  - Вторичные таблицы виртуальных методов (`SecondaryVTableLayout`), `vbase_offsets` и `vcall_offsets` для Itanium, `vbptr` и `VBTableLayout` (`??_8...`) с `vtordisp` для MSVC, дельты коррекции `this_adjustment` и формирование дескрипторов переходников `ThunkDescriptor` через `AbiContext::collect_thunks` (`_ZTh...`, `_ZTv...`, `W...`, `$4...`).
- **Манглинг имён (Itanium и MSVC)**:
  - Itanium C++ ABI (`_Z...`): вложенные имена `N...E`, сокращение `St` для `std::`, CV- и ref-квалификаторы, конструкторы (`C1`/`C2`), деструкторы (`D0`/`D1`/`D2`), подстановки в base-36 (`S_`, `S0_`, ..., `S10_`), шаблоны (`I...E`, `L<type><val>E`, `XadL_Z...EE`, подстановка префикса шаблона) и операторы (`nw`, `na`, `dl`, `da`, `aS`, `pl`, `mi`, `ml`, `dv`, `eq`, `ne`, `lt`, `le`, `gt`, `ge`, `cl`, `ix`, `pt`, `de`, `ad`, `cv<type>`).
  - MSVC x64 ABI (`?...`): обратный порядок областей видимости, раздельные таблицы backreferences `0`..`9` для имён и типов параметров (возвращаемый тип не попадает в таблицу типов), модификаторы доступа/виртуальности/статичности и квалификаторы `this` (`QEAA`, `QEBA`, `UEAA`, `SA`, ...), `??0`, `??1`, `??_G`, `??_7`, `??_8`, шаблоны (`?$Name@...@`) и операторы (`??2`, `??3`, `??_U`, `??_V`, `??4`, `??H`, `??G`, `??D`, `??K`, `??8`, `??9`, `??M`, `??N`, `??O`, `??P`, `??R`, `??A`, `??C`, `??I`, `??B`).
- **Классификация аргументов и возвращаемых значений**:
  - Классификация eightbytes в System V AMD64 (`INTEGER`, `SSE`, `NO_CLASS` для пустых структур), разбиение 9..16-байтных POD-структур на два регистра (`DirectSplitRegisters`) и передача нетривиальных структур по скрытому указателю (`IndirectByPointer`).
  - Позиционные слоты Win64 (`RCX`/`XMM0`..`R9`/`XMM3`), 32-байтный `shadow space`, смещения стековых слотов (`32 + 8*k`) и точные правила `sret`: отличие POD-структуры размером 8 байт от структуры с деструктором или нетривиальным копированием/перемещением, а также обязательный `sret` для возврата структур из нестатических методов в MSVC x64.
- **Метаданные RTTI и исключений (`RttiLayout`)**:
  - Itanium `_ZTI<type>`, `_ZTS<type>`, `_ZTV<type>` и раскладки `abi::__class_type_info` (16 Б), `abi::__si_class_type_info` (24 Б), `abi::__vmi_class_type_info` (`24 + 16*N` Б, `vmi_flags`, `ItaniumVmiBaseInfo::offset_flags`), а также RTTI примитивов и указателей.
  - MSVC `??_R0` (`RTTITypeDescriptor`), `??_R2` (`RTTIBaseClassArray`), `??_R3` (`RTTIClassHierarchyDescriptor`) и `??_R4` (`RTTICompleteObjectLocator`, 24 Б).

## 4. Структура репозитория

```text
.
├── CMakeLists.txt
├── LICENSE
├── README.md
├── README.RU.md
├── include/
│   └── cppabi/
│       ├── abi.hpp             # Фасад AbiContext, LoweredFunction, LoweredVirtualCall, ThunkDescriptor
│       ├── calling_conv.hpp    # Register, ArgLocation, ReturnLocation, CallAbiInfo, compute_call_abi
│       ├── itanium_mangler.hpp # ItaniumMangler (_Z..., _ZTh, _ZTv, _ZTV, _ZTI, _ZTS)
│       ├── layout.hpp          # ClassLayout, VTableLayout, SecondaryVTableLayout, VBTableLayout, RttiLayout
│       ├── msvc_mangler.hpp    # MsvcMangler (?..., ??_7, ??_8, ??_R0..??_R4, adjustor thunks)
│       └── types.hpp           # AST: Type, TemplateArg, OperatorKind, BaseSpecifier, RecordDecl, MethodDecl, FunctionDecl
├── src/
│   ├── calling_conv.cpp        # Понижение вызовов для SysV AMD64 и Win64 (MSVC / MinGW)
│   ├── itanium_mangler.cpp     # Манглер Itanium C++ ABI и словарь подстановок
│   ├── layout.cpp              # Расчёт раскладки одиночного/множественного/виртуального наследования и RTTI
│   └── msvc_mangler.cpp        # Манглер MSVC x64 ABI и таблицы backreferences
└── tests/
    └── test_abi.cpp            # Автономные модульные тесты на C++20 (assert, 11 групп тестов)
```

## 5. Сборка и интеграция в компилятор

### Подключение через CMake (`add_subdirectory`)

```cmake
add_subdirectory(third_party/cppabi-kit)
target_link_libraries(my_compiler PRIVATE cppabi::kit)
```

Опции CMake:
- `CPPABI_BUILD_TESTS` (по умолчанию `ON`): сборка тестового исполняемого файла `cppabi_tests`.
- `CPPABI_WARNINGS_AS_ERRORS` (по умолчанию `ON`): включение `-Wall -Wextra -Wpedantic -Werror` для GCC/Clang и `/W4 /WX` для MSVC.

### Прямая компиляция без CMake

```bash
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror -Iinclude \
    src/*.cpp my_compiler_codegen.cpp -o my_compiler
```

### Сборка и запуск тестов

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure -V
```

## 6. Пример использования в кодогенераторе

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

## 7. Границы применимости (Scope)

В текущую версию не входят:
- Манглинг произвольных SFINAE- и зависимых выражений (`decltype(...)`, произвольные AST-выражения за пределами целочисленных констант и указателей на глобальные символы в аргументах шаблонов).
- Генерация таблиц раскрутки стека DWARF (`.eh_frame`, LSDA) и Windows x64 SEH (`.pdata`, `.xdata`).
- Архитектуры, отличные от x86-64 (ARM64/AArch64, x86 32-bit `thiscall`/`stdcall`).
- Представление указателей на члены класса (`void (T::*)()`) и расширения ABI для Objective-C++ / CUDA.

## 8. Лицензия

Проект распространяется под лицензией [MIT](LICENSE).
