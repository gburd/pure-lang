# --enable-release builds without debugging information.
%global debug_package %{nil}

Name:           pure
Version:        0.68.1
Release:        1%{?dist}
Summary:        Functional programming language based on term rewriting
License:        GPL-3.0-or-later AND LGPL-3.0-or-later AND BSD-3-Clause
URL:            https://github.com/gburd/pure-lang
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  gcc-c++, make, flex, bison
BuildRequires:  llvm-devel >= 20.1, gmp-devel, mpfr-devel, readline-devel
Requires:       %{name}-libs%{?_isa} = %{version}-%{release}
# Inline C and C++ code, and the batch compiler.
Recommends:     clang, llvm, gcc-c++

%description
Pure is a functional programming language based on term rewriting. Its
interpreter compiles programs to native code with LLVM. This package is built
from the fork at the address above, which supports current LLVM versions.

%package        libs
Summary:        Pure runtime and standard library

%description    libs
The Pure runtime library, which programs can embed, and the library scripts.

%package        devel
Summary:        Header files for the Pure runtime library
Requires:       %{name}-libs%{?_isa} = %{version}-%{release}
Requires:       gmp-devel

%description    devel
Header files for writing modules in C, and for embedding Pure.

%prep
%autosetup

%build
%configure --enable-release --without-elisp --without-texmacs
%make_build

%install
%make_install

%check
make check
make check-embed
make check-dlopen
make check-safe

%files
%license COPYING COPYING.LESSER COPYING.LLVM
%doc NEWS README
%{_bindir}/pure
%{_mandir}/man1/pure.1*

%files libs
%license COPYING COPYING.LESSER COPYING.LLVM
%{_libdir}/libpure.so.8*
%{_libdir}/pure/

%files devel
%{_includedir}/pure/
%{_libdir}/libpure.so
%{_libdir}/pkgconfig/pure.pc

%changelog
* Fri Jan 01 2027 Greg Burd <greg@burd.me> - 0.68.1-1
- Release 0.68.1, see NEWS
