add_library(asteroid-perigram main.cpp)
set_target_properties(asteroid-perigram PROPERTIES PREFIX "")

asteroid_app_qml_module(asteroid-perigram
	main.qml
	Service.qml
	ChatPage.qml
	ChatsPage.qml
	Kinds.qml
	LoginPage.qml
	MessageDelegate.qml
	PasswordPage.qml
	QrCode.qml
	ReplyPage.qml
	RowDelegate.qml
	StatePage.qml
	WritePage.qml
)

target_link_libraries(
	asteroid-perigram
	PUBLIC
		Asteroid::AsteroidApp6
)

install(
	TARGETS asteroid-perigram
	DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
