# Calibration algorithm sources, shared by the application and its tests.
set(CALIBFIT_PORTABLE_SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/iface/CalibEngine.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/iface/ModelFactory.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/solvers/Dense.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/solvers/LevenbergMarquardt.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/solvers/Piecewise.cpp"
)
set(CALIBFIT_SOURCES
    ${CALIBFIT_PORTABLE_SOURCES}
    "${CMAKE_CURRENT_LIST_DIR}/codec/ModelCodecProtobuf.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/iface/ModelText.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/iface/PcModelAdapter.cpp"
)
