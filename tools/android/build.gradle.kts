plugins {
    kotlin("jvm") version "2.2.21"
}

group = "com.pierrequelin.foundation"
version = "0.3.1"

repositories {
    mavenCentral()
}

kotlin {
    jvmToolchain(17)
}

sourceSets {
    main {
        kotlin.setSrcDirs(listOf("../../src/tools/design/ipc/_android"))
        kotlin.include("**/*.kt")
    }
    test {
        kotlin.setSrcDirs(listOf("../../tests/tools/design/ipc"))
        kotlin.include("**/*.kt")
    }
}

dependencies {
    testImplementation("junit:junit:4.13.2")
}

tasks.jar {
    archiveFileName.set("classes.jar")
}
