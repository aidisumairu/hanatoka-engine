#	resvg (Apache-2.0 OR MIT), the SVG renderer behind hanatoka::svg: the splash's logo and the games' touch controls'
#	art, with the SVG filters (blurs, turbulence) and clipping (user, 2026-10-27: resvg instead of nanosvg).
#
#	resvg is Rust: its C API crate (crates/c-api, resvg.h) built as a static library by Corrosion (MIT), which runs cargo
#	for the build's target (Windows MSVC, Linux, Android arm64). Needs Rust (rustup, cargo on the PATH; for Android
#	`rustup target add aarch64-linux-android`). The pinned releases' source archives through FetchContent (checked by
#	their SHA-256), the crates from crates.io at Cargo.lock's versions (--locked). Its default features (text, system
#	fonts, raster images, svgz) off: our SVGs are shapes. Nothing of it is in the repo. Result: the target hanatoka::resvg.

set(HANATOKA_RESVG_VERSION "0.48.1")
set(HANATOKA_RESVG_SHA256 "40dafea6b4b9d01e9d28b6d49f1e912daf3e9055676ad9179a5a2db6e7386945")
set(HANATOKA_CORROSION_VERSION "0.6.1")
set(HANATOKA_CORROSION_SHA256 "e9e95b1ee2bad52681f347993fb1a5af5cce458c5ce8a2636c9e476e4babf8e3")

include(FetchContent)

FetchContent_Declare(corrosion
	URL "https://github.com/corrosion-rs/corrosion/archive/refs/tags/v${HANATOKA_CORROSION_VERSION}.tar.gz"
	URL_HASH "SHA256=${HANATOKA_CORROSION_SHA256}"
	DOWNLOAD_EXTRACT_TIMESTAMP ON)
FetchContent_MakeAvailable(corrosion)

FetchContent_Declare(resvg
	URL "https://github.com/linebender/resvg/archive/refs/tags/v${HANATOKA_RESVG_VERSION}.tar.gz"
	URL_HASH "SHA256=${HANATOKA_RESVG_SHA256}"
	DOWNLOAD_EXTRACT_TIMESTAMP ON
	SOURCE_SUBDIR no-cmake-project)		# cargo builds it
FetchContent_MakeAvailable(resvg)

corrosion_import_crate(
	MANIFEST_PATH "${resvg_SOURCE_DIR}/crates/c-api/Cargo.toml"
	CRATES resvg-capi
	CRATE_TYPES staticlib
	NO_DEFAULT_FEATURES
	LOCKED)
hanahanu_add_notice("resvg" "${resvg_SOURCE_DIR}/LICENSE-MIT")

# The crates it's built from (cargo tree: normal dependencies, these features) and each one's license file from cargo's
# registry (the MIT one of a dual license), for the packages' notices; a crate without one noted by its license's name
execute_process(
	COMMAND "${Rust_CARGO_CACHED}" tree --manifest-path "${resvg_SOURCE_DIR}/crates/c-api/Cargo.toml" --locked
		--no-default-features -e normal --prefix none --format "{p}|{l}"
	OUTPUT_VARIABLE resvg_crates
	RESULT_VARIABLE resvg_tree_result)
if (NOT resvg_tree_result EQUAL 0)
	message(FATAL_ERROR "resvg: cargo tree failed (${resvg_tree_result})")
endif()
if (DEFINED ENV{CARGO_HOME})
	set(resvg_cargo_home "$ENV{CARGO_HOME}")
else()
	file(TO_CMAKE_PATH "$ENV{HOME}$ENV{USERPROFILE}/.cargo" resvg_cargo_home)
endif()
string(REPLACE "\n" ";" resvg_crates "${resvg_crates}")
list(REMOVE_DUPLICATES resvg_crates)
foreach(line IN LISTS resvg_crates)
	# "name vX.Y.Z|license"; resvg's own crates (a path in brackets) and repeats ("(*)") skipped
	if (line MATCHES "\\(" OR NOT line MATCHES "^([^ |]+) v([^ |]+)\\|(.*)$")		# (the capture last: a match resets it)
		continue()
	endif()
	set(crate "${CMAKE_MATCH_1}")
	set(version "${CMAKE_MATCH_2}")
	set(license "${CMAKE_MATCH_3}")
	file(GLOB files "${resvg_cargo_home}/registry/src/*/${crate}-${version}/LICENSE-MIT*")
	if (NOT files)
		file(GLOB files "${resvg_cargo_home}/registry/src/*/${crate}-${version}/LICENSE*"
			"${resvg_cargo_home}/registry/src/*/${crate}-${version}/COPYING*")
	endif()
	if (files)
		list(GET files 0 file)
	else()
		set(file "${CMAKE_CURRENT_BINARY_DIR}/resvg-notices/${crate}.txt")
		file(WRITE "${file}" "${crate} ${version}: ${license} (the crate has no license file)\n")
	endif()
	hanahanu_add_notice("${crate} ${version} (resvg)" "${file}")
endforeach()

add_library(hanatoka_resvg INTERFACE)
add_library(hanatoka::resvg ALIAS hanatoka_resvg)
target_link_libraries(hanatoka_resvg INTERFACE resvg)
target_include_directories(hanatoka_resvg SYSTEM INTERFACE "${resvg_SOURCE_DIR}/crates/c-api")
