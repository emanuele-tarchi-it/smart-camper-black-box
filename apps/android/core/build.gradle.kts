// Nucleo senza Android: si prova su qualunque computer.
plugins { id("org.jetbrains.kotlin.jvm") }

kotlin {
    compilerOptions { jvmTarget = org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17 }
}
java {
    sourceCompatibility = JavaVersion.VERSION_17
    targetCompatibility = JavaVersion.VERSION_17
}
dependencies { testImplementation("junit:junit:4.13.2") }
tasks.test {
    inputs.property("ageVectors", System.getenv("AGE_VECTORS") ?: "")
    testLogging {
        events("failed", "skipped")
        showStandardStreams = true
        exceptionFormat = org.gradle.api.tasks.testing.logging.TestExceptionFormat.FULL
    }
}
