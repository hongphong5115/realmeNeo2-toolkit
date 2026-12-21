import java.io.File

plugins {
    alias(libs.plugins.agp.app)
    alias(libs.plugins.compose.compiler)
}

android {
    namespace = "org.susfs.manager"
    compileSdk {
        version = release(37) {
            minorApiLevel = 2
        }
    }

    defaultConfig {
        applicationId = "org.susfs.manager"
        minSdk = 26
        targetSdk = 35
        versionCode = 204000
        versionName = "v2.4.0"
    }

    signingConfigs {
        create("release") {
            val ksPath = System.getenv("SUSFS_KEYSTORE")
                ?: File(rootDir, "../../out/keystore/susfs_release.jks").canonicalPath
            val ksFile = File(ksPath)
            if (ksFile.exists()) {
                storeFile = ksFile
                storePassword = System.getenv("SUSFS_KEYSTORE_PASS") ?: "susfs240"
                keyAlias = System.getenv("SUSFS_KEY_ALIAS") ?: "susfs"
                keyPassword = System.getenv("SUSFS_KEY_PASS") ?: "susfs240"
            }
        }
    }

    buildTypes {
        release {
            isMinifyEnabled = true
            isShrinkResources = true
            proguardFiles(
                getDefaultProguardFile("proguard-android-optimize.txt"),
                "proguard-rules.pro"
            )
            val ks = signingConfigs.getByName("release")
            signingConfig = if (ks.storeFile != null) ks else signingConfigs.getByName("debug")
        }
        debug {
            isMinifyEnabled = false
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_21
        targetCompatibility = JavaVersion.VERSION_21
    }

    buildFeatures {
        compose = true
        buildConfig = true
    }

    packaging {
        resources {
            excludes += "/META-INF/{AL2.0,LGPL2.1}"
        }
    }
}

dependencies {
    implementation(libs.androidx.core.ktx)
    implementation(libs.androidx.activity.compose)
    implementation(platform(libs.androidx.compose.bom))
    implementation(libs.androidx.compose.ui)
    implementation(libs.androidx.compose.foundation)
    implementation(libs.androidx.compose.material3)
    implementation(libs.androidx.compose.material.icons.extended)
    implementation(libs.androidx.lifecycle.runtime.compose)
    implementation(libs.kotlinx.coroutines.android)

    implementation(libs.miuix.ui)
    implementation(libs.miuix.preference)
    implementation(libs.miuix.icons.symbol)
    implementation(libs.miuix.blur)
    implementation(libs.miuix.glass)

    implementation(libs.libsu.core)
}
