if (NOT EXISTS "C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/245-pruebas/pc7/install_manifest.txt")
    message(FATAL_ERROR "Cannot find install manifest: \"C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/245-pruebas/pc7/install_manifest.txt\"")
endif(NOT EXISTS "C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/245-pruebas/pc7/install_manifest.txt")

file(READ "C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/buzon-xbox/245-pruebas/pc7/install_manifest.txt" files)
string(REGEX REPLACE "\n" ";" files "${files}")
foreach (file ${files})
    message(STATUS "Uninstalling \"$ENV{DESTDIR}${file}\"")
    execute_process(
        COMMAND C:/Program Files/Microsoft Visual Studio/2022/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe -E remove "$ENV{DESTDIR}${file}"
        OUTPUT_VARIABLE rm_out
        RESULT_VARIABLE rm_retval
    )
    if(NOT ${rm_retval} EQUAL 0)
        message(FATAL_ERROR "Problem when removing \"$ENV{DESTDIR}${file}\"")
    endif (NOT ${rm_retval} EQUAL 0)
endforeach(file)

