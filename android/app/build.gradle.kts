plugins { id("com.android.application") }

android {
    namespace = "ch.plum.dishonoredrecomp"
    compileSdk = 35
    ndkVersion = "27.3.13750724"
    buildToolsVersion = "35.0.0"
    defaultConfig {
        // Fork build: its own application id (and signing key), so that it installs next to
        // the official release instead of replacing it. The Java package stays the same.
        applicationId = "ch.plum.dishonoredrecomp.xperia"
        minSdk = 29
        targetSdk = 35
        versionCode = 2
        versionName = "0.1.0-x2"
        ndk { abiFilters += "arm64-v8a" }
    }
    // libdishonoredrecomp.so (clean-room runtime + Lazy JIT or local self-built AOT bundle)
    // is built via ./build.sh and never committed.
    packaging {
        jniLibs {
            useLegacyPackaging = true
            keepDebugSymbols += "**/libvulkan_turnip.so"
        }
    }
    buildTypes {
        getByName("debug") { isDebuggable = true }
    }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}
