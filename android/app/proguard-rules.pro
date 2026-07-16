# Add project specific ProGuard rules here.
# By default, the R8 compiler will shrink, obfuscate, and optimize your code.
-keep class com.joradvora.MainActivity { *; }
-keepclassmembers class com.joradvora.MainActivity {
    native <methods>;
}