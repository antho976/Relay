// Leaf's Android shell. The app is Rust (native/crates/leaf-app, built into src/main/jniLibs by
// tools/build-lib.sh); Gradle packs it with GameActivity, the AndroidX activity that gives a native
// app the soft keyboard. The one Java class, LeafActivity, hands Back to Rust, hides the system
// bars while reading, brings picked books in, shares notes, copies words and draws PDF pages
// (PdfRenderer). No Kotlin.
plugins {
    alias(libs.plugins.android.application)
}

// The build number: the commit count, the same one tools/build-lib.sh builds the library with
// (LEAF_BUILD, which the app compares with the server's /v1/app/latest). LEAF_BUILD wins when set.
val leafBuild: Int = (System.getenv("LEAF_BUILD")?.trim()?.toIntOrNull()
    ?: providers.exec {
        commandLine("git", "rev-list", "--count", "HEAD")
        workingDir = rootDir
        isIgnoreExitValue = true
    }.standardOutput.asText.get().trim().toIntOrNull()
    ?: 1)

android {
    namespace = "com.quietsoftware.leaf"
    compileSdk = 37

    defaultConfig {
        applicationId = "com.quietsoftware.leaf"
        minSdk = 26
        targetSdk = 36
        versionCode = leafBuild
        versionName = "0.$leafBuild"
    }

    // Leaf's key: the one every Leaf on the owner's phone was signed with (this PC's debug key,
    // certificate SHA-256 DD:59:D5:89…, 2026-11-28), named here rather than left to whatever debug
    // key the machine has. An update signed with any other key doesn't install over Leaf, and
    // installing it fresh would wipe the phone's books and downloads. tools/publish-apk.sh refuses
    // an APK not signed with it. A copy is kept on server1 (README, "The signing key").
    signingConfigs {
        create("leaf") {
            storeFile = file(System.getenv("LEAF_KEYSTORE") ?: "${System.getProperty("user.home")}/.android/debug.keystore")
            storePassword = System.getenv("LEAF_KEYSTORE_PASSWORD") ?: "android"
            keyAlias = System.getenv("LEAF_KEY_ALIAS") ?: "androiddebugkey"
            keyPassword = System.getenv("LEAF_KEY_PASSWORD") ?: "android"
        }
    }

    buildTypes {
        release {
            isMinifyEnabled = false
            signingConfig = signingConfigs.getByName("leaf")
        }
    }
}

// The library is built outside Gradle (tools/build-lib.sh). Without it the APK would install and
// crash at launch, so the build stops and says what to run.
val checkNativeLib = tasks.register("checkNativeLib") {
    val jniLibsDir = layout.projectDirectory.dir("src/main/jniLibs").asFile
    doLast {
        val libs = jniLibsDir.listFiles()?.filter { File(it, "libleaf.so").isFile }.orEmpty()
        if (libs.isEmpty()) {
            throw GradleException("No libleaf.so under ${jniLibsDir}: run native/tools/build-lib.sh [abi ...] first")
        }
    }
}
tasks.named("preBuild") { dependsOn(checkNativeLib) }

dependencies {
    // The version android-activity 0.6 is written against.
    implementation("androidx.games:games-activity:4.4.0")
    implementation("androidx.appcompat:appcompat:1.7.1")
    implementation("androidx.core:core:1.17.0")
}
