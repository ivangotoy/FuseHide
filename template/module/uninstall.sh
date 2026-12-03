#!/system/bin/sh
# Module removal: drop the hide config snapshot the module saved in MediaProvider's
# device-protected data (HideConfigStore, shared prefs "hide_config_snapshot").
for prefs in /data/user_de/*/com.android.providers.media.module/shared_prefs \
    /data/user_de/*/com.google.android.providers.media.module/shared_prefs; do
  rm -f "$prefs/hide_config_snapshot.xml" "$prefs/hide_config_snapshot.xml.bak"
done
exit 0
