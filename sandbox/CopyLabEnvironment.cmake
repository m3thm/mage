if(EXISTS "${SOURCE_HDR}")
    file(MAKE_DIRECTORY "${OUTPUT_DIR}")
    configure_file("${SOURCE_HDR}" "${OUTPUT_DIR}/workshop.hdr" COPYONLY)
endif()