Name:       zhihu_sailfish
Summary:    Zhihu reader for Sailfish OS
Version:    0.1.0
Release:    1
Group:      Applications/Internet
License:    GPL-3.0-or-later
URL:        https://github.com/hawkqiang/zhihu_web
Source0:    %{name}-%{version}.tar.bz2

# The Sailfish target sysroot already provides Qt5, Sailfish.Silica and
# libsailfishapp (its pkgconfig/QML files are not owned by any RPM), so the
# cross build does not declare BuildRequires for them.

%description
Native Sailfish Silica client for reading Zhihu hot list, recommendations,
search results, questions, answers and comments.

%prep
%setup -q -n %{name}-%{version}

%build
%qmake5 PREFIX=%{_prefix}
make %{?_smp_mflags}

%install
make install INSTALL_ROOT=%{buildroot}

%files
%defattr(-,root,root,-)
%{_bindir}/%{name}
%{_datadir}/%{name}/
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/86x86/apps/%{name}.png
%{_datadir}/icons/hicolor/108x108/apps/%{name}.png
%{_datadir}/icons/hicolor/128x128/apps/%{name}.png
%{_datadir}/icons/hicolor/172x172/apps/%{name}.png
%{_datadir}/icons/hicolor/256x256/apps/%{name}.png

%changelog
* Wed Dec 2 2026 zhihu_sailfish <dev@localhost> - 0.1.0-1
- Initial native Silica client for Sailfish OS
