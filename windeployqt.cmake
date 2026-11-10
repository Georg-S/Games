find_package(Qt6Core REQUIRED)

# get absolute path to qmake, then use it to find windeployqt executable

get_target_property(QT_QMAKE_EXECUTABLE Qt6::qmake IMPORTED_LOCATION)
get_filename_component(QT_BIN_DIR "${QT_QMAKE_EXECUTABLE}" DIRECTORY)
find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${QT_BIN_DIR}")


function(windeployqt target)

    # POST_BUILD step
    # - after build, we have a bin/lib for analyzing qt dependencies
    # - we run windeployqt on target and deploy Qt libs
	
	add_custom_command(TARGET ${target} POST_BUILD
        COMMAND "${WINDEPLOYQT_EXECUTABLE}" --dir "$<TARGET_FILE_DIR:${target}>"
                                            "$<TARGET_FILE:${target}>"
        COMMENT "Running windeployqt..."
    )

    # add_custom_command(TARGET ${target} POST_BUILD
        # COMMAND "${_qt_bin_dir}/windeployqt.exe"         
                # --verbose 1
                # --release
                # --no-svg
                # --no-opengl
                # --no-opengl-sw
                # --no-compiler-runtime
                # --no-system-d3d-compiler
				# --no-translations
                # \"$<TARGET_FILE:${target}>\"
        # COMMENT "Deploying Qt libraries using windeployqt for compilation target '${target}' ..."
    # )

endfunction()
