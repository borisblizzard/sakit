# the native code looks up this class and its members by name (JNI), and with them the classes in the types of its members
-keep,includedescriptorclasses class com.sakit.NativeInterface { *; }
