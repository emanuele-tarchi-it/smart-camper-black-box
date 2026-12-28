// Nucleo senza Android: si prova su qualunque computer con un JDK.
plugins { id("org.jetbrains.kotlin.jvm") }

kotlin {
    compilerOptions {
        jvmTarget = org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17
        allWarningsAsErrors = true
    }
}
java {
    sourceCompatibility = JavaVersion.VERSION_17
    targetCompatibility = JavaVersion.VERSION_17
}

// L'elenco delle parole e' quello del firmware: una copia sola nel repository.
val wordList = tasks.register("wordList") {
    val source = rootProject.file("../../lib/vault/WordList.cpp")
    val output = layout.buildDirectory.dir("generated/words")
    val license = rootProject.file("../../LICENSE")
    inputs.files(source, license)
    outputs.dir(output)
    doLast {
        val words = Regex("\"([a-z]+)\"").findAll(source.readText()).map { it.groupValues[1] }.toList()
        check(words.size == 2048) { "elenco delle parole incompleto: ${words.size}" }
        output.get().file("scbb/companion/core/words.txt").asFile.apply { parentFile.mkdirs() }.writeText(words.joinToString("\n"))
        license.copyTo(output.get().file("scbb/companion/core/GPL-3.0.txt").asFile, overwrite = true)
    }
}
sourceSets.main { resources.srcDir(wordList) }

dependencies {
    implementation("com.google.zxing:core:3.5.4")
    // Le stesse funzioni di libsodium del firmware. L'app aggiunge la variante per Android, i test questa per PC.
    // Non la 5.2.0: chiede Java 21.
    compileOnly("com.goterl:lazysodium-java:5.1.4")
    testImplementation("com.goterl:lazysodium-java:5.1.4")
    testImplementation("junit:junit:4.13.2")
}
tasks.test {
    // Un'altra implementazione (tools/check_files.py) riapre il file di correzioni scritto dai test.
    systemProperty("fixes.out", layout.buildDirectory.file("prova.scbc").get().asFile.path)
    inputs.file(rootProject.file("../../docs/m3-privacy.md"))
    systemProperty("privacy.doc", rootProject.file("../../docs/m3-privacy.md").path)
    inputs.dir(rootProject.file("../../docs/scbb-vectors"))
    systemProperty("vectors", rootProject.file("../../docs/scbb-vectors").path)
    maxParallelForks = 2
    testLogging {
        events("failed", "skipped")
        exceptionFormat = org.gradle.api.tasks.testing.logging.TestExceptionFormat.FULL
    }
}
