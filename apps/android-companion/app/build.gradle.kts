plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.plugin.compose")
}

// Firma stabile, facoltativa: file e password arrivano solo dall'ambiente, mai dal repository. Vedi README.
val keystore: String? = System.getenv("SCBB_KEYSTORE")?.takeIf { it.isNotEmpty() }

android {
    namespace = "it.scbb.companion"
    compileSdk = 36
    defaultConfig {
        applicationId = "it.scbb.companion"
        minSdk = 28
        targetSdk = 36
        versionCode = 1
        versionName = "0.1.0"
        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"
    }
    if (keystore != null) signingConfigs.getByName("debug") {
        storeFile = file(keystore)
        storePassword = System.getenv("SCBB_KEYSTORE_PASSWORD")
        keyAlias = System.getenv("SCBB_KEY_ALIAS")
        keyPassword = System.getenv("SCBB_KEYSTORE_PASSWORD")
    }
    buildTypes { debug { applicationIdSuffix = ".debug" } }
    buildFeatures { compose = true }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    // Diario di prova creato da tools/check_files.py: serve solo alla prova sull'emulatore.
    sourceSets.getByName("androidTest").assets.srcDir(rootProject.file("build/demo"))
    lint {
        abortOnError = true
        textReport = true
        // Gli aggiornamenti delle librerie si decidono a mano, non fermano la CI.
        disable += setOf("GradleDependency", "NewerVersionAvailable", "AndroidGradlePluginVersion", "OldTargetApi")
    }
}

dependencies {
    implementation(project(":core"))
    implementation("com.goterl:lazysodium-android:5.2.0@aar")
    implementation("net.java.dev.jna:jna:5.17.0@aar")
    implementation(platform("androidx.compose:compose-bom:2026.04.01"))
    implementation("androidx.compose.material3:material3")
    implementation("androidx.activity:activity-compose:1.12.4")
    implementation("androidx.camera:camera-camera2:1.6.2")
    implementation("androidx.camera:camera-lifecycle:1.6.2")
    implementation("androidx.camera:camera-compose:1.6.2")

    androidTestImplementation("androidx.test.uiautomator:uiautomator:2.3.0")
    androidTestImplementation("androidx.test:runner:1.7.0")
    androidTestImplementation("androidx.test.ext:junit:1.3.0")
    androidTestImplementation("com.google.zxing:core:3.5.4")
}
