#	hanatoka_target_options(<target>): libhanahanu's compiler settings (hanahanu_target_options: C++20, warnings, UTF-8
#	sources, HANAHANU_ASSERTS in Debug and RelWithDebInfo) for Hanatoka's own targets.

function(hanatoka_target_options target)
	hanahanu_target_options(${target})
endfunction()
