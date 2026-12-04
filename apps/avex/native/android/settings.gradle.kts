// Avex RS's Android shell, its own Gradle project: run Gradle from here (apps/avex/native/android),
// never from apps/avex/forge-android, which is the Kotlin app's. Laid out as Relay Code's
// (apps/relay-code), with the root inside native/ so nothing else in apps/avex is part of it.
pluginManagement {
    repositories {
        google {
            content {
                includeGroupByRegex("com\\.android.*")
                includeGroupByRegex("com\\.google.*")
                includeGroupByRegex("androidx.*")
            }
        }
        mavenCentral()
        gradlePluginPortal()
    }
}
plugins {
    id("org.gradle.toolchains.foojay-resolver-convention") version "1.0.0"
}

dependencyResolutionManagement {
    repositoriesMode.set(RepositoriesMode.FAIL_ON_PROJECT_REPOS)
    repositories {
        google()
        mavenCentral()
    }
}

rootProject.name = "AvexRS"
// Avex RS is Rust (../crates/avex-rs). This one module packs its library with GameActivity and
// the one Java class Android requires (AvexActivity).
include(":app")
