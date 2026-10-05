if(NOT DEFINED TOOLCL_ARCHIVE)
    message(FATAL_ERROR "TOOLCL_ARCHIVE is required")
endif()

if(NOT DEFINED TOOLCL_CHECKSUM)
    message(FATAL_ERROR "TOOLCL_CHECKSUM is required")
endif()

file(SHA256 "${TOOLCL_ARCHIVE}" TOOLCL_HASH)

get_filename_component(
    TOOLCL_FILENAME
    "${TOOLCL_ARCHIVE}"
    NAME
)

file(
    WRITE
    "${TOOLCL_CHECKSUM}"
    "${TOOLCL_HASH}  ${TOOLCL_FILENAME}\n"
)
