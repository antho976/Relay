// Avex RS's Android shell. The app is Rust (../crates/avex-rs, built into src/main/jniLibs by
// ../tools/build-lib.sh); Gradle packs it with GameActivity. Ten small Java classes carry out what
// Rust decides (AvexActivity, Shell, WorkoutService, RestAlarm, Notices, WatchLink, WatchListener,
// HealthReader, HealthRationale, Reminders; ../README.md). No Kotlin. Relay Code's module (apps/relay-code/native/android), trimmed.
plugins {
    alias(libs.plugins.android.application)
}

android {
    namespace = "com.quietsoftware.avex.rs"
    compileSdk = 37

    defaultConfig {
        // Its own id: it installs beside the Kotlin app (com.quietsoftware.avex).
        applicationId = "com.quietsoftware.avex.rs"
        minSdk = 26
        targetSdk = 36
        versionCode = 1
        versionName = "0.1"
    }

    buildTypes {
        release {
            isMinifyEnabled = false
            // No release key: the debug key, as Relay Code's personal build.
            signingConfig = signingConfigs.getByName("debug")
        }
    }
}

// The library is built outside Gradle (../tools/build-lib.sh). Without it the APK would install
// and crash at launch, so the build stops and says what to run.
val checkNativeLib = tasks.register("checkNativeLib") {
    val jniLibsDir = layout.projectDirectory.dir("src/main/jniLibs").asFile
    doLast {
        val libs = jniLibsDir.listFiles()?.filter { File(it, "libavex.so").isFile }.orEmpty()
        if (libs.isEmpty()) {
            throw GradleException("No libavex.so under ${jniLibsDir}: run native/tools/build-lib.sh [abi ...] first")
        }
    }
}
tasks.named("preBuild") { dependsOn(checkNativeLib) }

dependencies {
    // The version android-activity 0.6 is written against.
    implementation("androidx.games:games-activity:4.4.0")
    implementation("androidx.appcompat:appcompat:1.7.1")
    implementation("androidx.core:core:1.17.0")
    // The watch link (WatchLink, WatchListener): the Wearable Data Layer, the version the Kotlin app
    // uses (forge-android/gradle/libs.versions.toml). Bluetooth to the watch; it needs no INTERNET.
    implementation("com.google.android.gms:play-services-wearable:20.0.1")
}
