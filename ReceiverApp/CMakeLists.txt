qt_add_executable(CameraStream
    main.cpp
    ReceiverConfig.cpp ReceiverConfig.h
    ReceiverController.cpp ReceiverController.h
    network/CameraUdpReceiver.cpp network/CameraUdpReceiver.h
    network/GpsUdpReceiver.cpp network/GpsUdpReceiver.h
    network/MotorUdpLink.cpp network/MotorUdpLink.h
)
qt_add_resources(CameraStream "camera_stream_qml" PREFIX "/" FILES main.qml)
target_link_libraries(CameraStream PRIVATE SharedProtocol Qt6::Core Qt6::Network Qt6::Quick Qt6::Qml Qt6::QuickControls2)
target_include_directories(CameraStream PRIVATE ../Shared/include)
