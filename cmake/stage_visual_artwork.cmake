cmake_minimum_required(VERSION 3.24)

file(GLOB_RECURSE artwork
    RELATIVE "${source}/assets"
    "${source}/assets/icons/*.svg"
    "${source}/assets/light/*.svg"
    "${source}/assets/icon-library/glyphs/*.svg"
    "${source}/assets/cursors/glyphs/*.svg"
    "${source}/assets/ui/*.svg")
list(APPEND artwork icons/app-map.json cursors/map.json)

file(GLOB_RECURSE installed RELATIVE "${destination}" "${destination}/*")
foreach(path IN LISTS artwork)
    get_filename_component(directory "${destination}/${path}" DIRECTORY)
    file(MAKE_DIRECTORY "${directory}")
    file(COPY_FILE "${source}/assets/${path}" "${destination}/${path}" ONLY_IF_DIFFERENT)
endforeach()

file(MAKE_DIRECTORY "${destination}/notices")
foreach(path IN ITEMS NOTICE.md THIRD-PARTY-LICENSES LICENSES/Kooka-Pictura-Icons-MIT.txt)
    get_filename_component(name "${path}" NAME)
    file(COPY_FILE "${source}/${path}" "${destination}/notices/${name}" ONLY_IF_DIFFERENT)
    list(APPEND artwork "notices/${name}")
endforeach()

# The staging directory belongs to this target. Drop assets removed from the source catalog.
foreach(path IN LISTS installed)
    if(NOT path IN_LIST artwork)
        file(REMOVE "${destination}/${path}")
    endif()
endforeach()
