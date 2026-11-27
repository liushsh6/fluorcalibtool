add_library(ItemData STATIC
    middle/service/ItemEditSession.cpp middle/service/ItemEditSession.h
    database/item/ItemValueOps.cpp database/item/ItemValidation.cpp
    database/store/DatabaseInitializer.cpp database/store/ItemRepository.cpp
    database/store/ItemArchive.cpp
    database/po/ItemPo.cpp database/po/ItemPo.h
    database/po/SubItemPo.cpp database/po/SubItemPo.h
    database/po/SampTypePo.cpp database/po/SampTypePo.h
    database/po/PeakPo.cpp database/po/PeakPo.h
    database/po/FittingPo.cpp database/po/FittingPo.h
    database/po/FittPointPo.cpp database/po/FittPointPo.h
    database/po/RangeProfilePo.cpp database/po/RangeProfilePo.h
    database/po/RangePo.cpp database/po/RangePo.h
    database/po/BindingPo.cpp database/po/BindingPo.h
    database/po/RawDataPo.cpp database/po/RawDataPo.h
    database/codec/ItemProtoMapper.cpp database/codec/ItemPackageCodec.cpp
    ${CALIBFIT_SOURCES} ${PROTO_SRCS} ${PROTO_HDRS} ${BASE45_FILES})
target_compile_features(ItemData PUBLIC cxx_std_17)
target_include_directories(ItemData PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/public/utils/base45" "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(ItemData PUBLIC Qt5::Core Qt5::Sql QxOrm::QxOrm protobuf::libprotobuf ZLIB::ZLIB)
if(MSVC)
    target_compile_options(ItemData PUBLIC /utf-8)
endif()
