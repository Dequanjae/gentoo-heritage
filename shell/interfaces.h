static const char interfaces[]=
"<node>"
"<interface name=\"org.freedesktop.Notifications\">"
"<method name=\"Notify\"><arg type=\"s\"/><arg type=\"u\"/><arg type=\"s\"/><arg type=\"s\"/><arg type=\"s\"/><arg type=\"as\"/><arg type=\"a{sv}\"/><arg type=\"i\"/><arg type=\"u\" direction=\"out\"/></method>"
"<method name=\"CloseNotification\"><arg type=\"u\"/></method>"
"<method name=\"GetCapabilities\"><arg type=\"as\" direction=\"out\"/></method>"
"<method name=\"GetServerInformation\"><arg type=\"s\" direction=\"out\"/><arg type=\"s\" direction=\"out\"/><arg type=\"s\" direction=\"out\"/><arg type=\"s\" direction=\"out\"/></method>"
"<signal name=\"NotificationClosed\"><arg type=\"u\"/><arg type=\"u\"/></signal>"
"</interface>"
"<interface name=\"org.gentoo.Heritage\"><method name=\"Menu\"/><method name=\"Power\"/><method name=\"Settings\"/><method name=\"Show\"/><method name=\"Help\"/></interface>"
"</node>";
