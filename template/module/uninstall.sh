#!/system/bin/sh
# Module removal: drop the hide config snapshot and the pinned FuseHide app certificate the module
# saved in MediaProvider's device-protected data (HideConfigStore, shared prefs
# "hide_config_snapshot"; CompanionTrust, files/fusehide_companion_cert).
for data in /data/user_de/*/com.android.providers.media.module \
    /data/user_de/*/com.google.android.providers.media.module; do
  rm -f "$data/shared_prefs/hide_config_snapshot.xml" "$data/shared_prefs/hide_config_snapshot.xml.bak"
  rm -f "$data/files/fusehide_companion_cert" "$data/files/fusehide_companion_cert.tmp"
done
exit 0
