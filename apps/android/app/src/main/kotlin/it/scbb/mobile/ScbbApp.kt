package it.scbb.mobile

import android.app.Application

class ScbbApp : Application() {
    override fun onCreate() {
        super.onCreate()
        Node.start(this)
    }
}
