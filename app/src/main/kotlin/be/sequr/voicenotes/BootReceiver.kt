// SPDX-License-Identifier: GPL-3.0-or-later
package be.sequr.voicenotes

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent

/**
 * Restores the media session for the headset button after a reboot. The Application's onCreate() already handles
 * transcription jobs and cleanup scheduling on Io.executor when the process starts (which this receiver triggers),
 * so this receiver only needs to restart the media service.
 */
class BootReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) {
        if (intent.action != Intent.ACTION_BOOT_COMPLETED) return
        VoiceNotesMediaService.restoreIfEnabled(context)
    }
}
