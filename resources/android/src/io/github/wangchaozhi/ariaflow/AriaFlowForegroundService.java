package io.github.wangchaozhi.ariaflow;

import android.Manifest;
import android.app.Activity;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.content.pm.ServiceInfo;
import android.os.Build;
import android.os.IBinder;
import android.os.PowerManager;

/**
 * Android Foreground Keep-Alive Service for AriaFlow active downloads.
 * Keeps on-device downloads running smoothly when the app is backgrounded
 * and displays live speed and active task count in a low-priority notification.
 */
public class AriaFlowForegroundService extends Service {
    private static final String CHANNEL_ID = "ariaflow_active_downloads";
    private static final int NOTIFICATION_ID = 10042;
    private static final int REQ_CODE_NOTIFICATIONS = 4201;
    private static final String EXTRA_ACTIVE_COUNT = "active_count";
    private static final String EXTRA_SPEED_TEXT = "speed_text";

    private PowerManager.WakeLock wakeLock;

    public static void requestNotificationPermission(Context context) {
        if (context == null || Build.VERSION.SDK_INT < 33) {
            return;
        }
        if (!(context instanceof Activity)) {
            return;
        }
        Activity activity = (Activity) context;
        if (activity.checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)
                != PackageManager.PERMISSION_GRANTED) {
            activity.requestPermissions(
                new String[]{Manifest.permission.POST_NOTIFICATIONS},
                REQ_CODE_NOTIFICATIONS
            );
        }
    }

    public static void startOrUpdate(Context context, int activeCount, String speedText) {
        if (context == null) {
            return;
        }
        if (activeCount <= 0) {
            stop(context);
            return;
        }
        Intent intent = new Intent(context, AriaFlowForegroundService.class);
        intent.putExtra(EXTRA_ACTIVE_COUNT, activeCount);
        intent.putExtra(EXTRA_SPEED_TEXT, speedText != null ? speedText : "0 B/s");
        try {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                context.startForegroundService(intent);
            } else {
                context.startService(intent);
            }
        } catch (Throwable ignored) {
            // Avoid crashing if background start is temporarily restricted by OEM battery policy
        }
    }

    public static void stop(Context context) {
        if (context == null) {
            return;
        }
        try {
            context.stopService(new Intent(context, AriaFlowForegroundService.class));
        } catch (Throwable ignored) {
        }
    }

    @Override
    public void onCreate() {
        super.onCreate();
        ensureNotificationChannel();
        acquireWakeLock();
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        int activeCount = 1;
        String speedText = "0 B/s";
        if (intent != null) {
            activeCount = intent.getIntExtra(EXTRA_ACTIVE_COUNT, 1);
            String extraSpeed = intent.getStringExtra(EXTRA_SPEED_TEXT);
            if (extraSpeed != null && !extraSpeed.isEmpty()) {
                speedText = extraSpeed;
            }
        }

        if (activeCount <= 0) {
            stopSelf();
            return START_NOT_STICKY;
        }

        Notification notification = buildNotification(activeCount, speedText);
        if (Build.VERSION.SDK_INT >= 34) {
            startForeground(NOTIFICATION_ID, notification, ServiceInfo.FOREGROUND_SERVICE_TYPE_DATA_SYNC);
        } else {
            startForeground(NOTIFICATION_ID, notification);
        }
        return START_STICKY;
    }

    @Override
    public void onDestroy() {
        releaseWakeLock();
        stopForeground(true);
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }

    private void ensureNotificationChannel() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            NotificationManager nm = (NotificationManager) getSystemService(Context.NOTIFICATION_SERVICE);
            if (nm == null) {
                return;
            }
            NotificationChannel channel = new NotificationChannel(
                CHANNEL_ID,
                "AriaFlow Downloads",
                NotificationManager.IMPORTANCE_LOW
            );
            channel.setDescription("Active download progress and background keep-alive");
            channel.setShowBadge(false);
            nm.createNotificationChannel(channel);
        }
    }

    private Notification buildNotification(int activeCount, String speedText) {
        Intent launchIntent = getPackageManager().getLaunchIntentForPackage(getPackageName());
        PendingIntent pendingIntent = null;
        if (launchIntent != null) {
            launchIntent.setFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP | Intent.FLAG_ACTIVITY_CLEAR_TOP);
            int piFlags = PendingIntent.FLAG_UPDATE_CURRENT;
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.M) {
                piFlags |= PendingIntent.FLAG_IMMUTABLE;
            }
            pendingIntent = PendingIntent.getActivity(this, 0, launchIntent, piFlags);
        }

        Notification.Builder builder;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            builder = new Notification.Builder(this, CHANNEL_ID);
        } else {
            builder = new Notification.Builder(this);
        }

        int iconRes = getApplicationInfo().icon;
        builder.setSmallIcon(iconRes != 0 ? iconRes : android.R.drawable.stat_sys_download)
               .setContentTitle("AriaFlow · " + activeCount + " 个任务下载中")
               .setContentText("当前速度 ↓ " + speedText + " · 后台保活运行中")
               .setOngoing(true)
               .setOnlyAlertOnce(true);

        if (pendingIntent != null) {
            builder.setContentIntent(pendingIntent);
        }
        return builder.build();
    }

    private void acquireWakeLock() {
        try {
            if (wakeLock == null) {
                PowerManager pm = (PowerManager) getSystemService(Context.POWER_SERVICE);
                if (pm != null) {
                    wakeLock = pm.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "AriaFlow::DownloadKeepAlive");
                    wakeLock.setReferenceCounted(false);
                }
            }
            if (wakeLock != null && !wakeLock.isHeld()) {
                wakeLock.acquire(4 * 60 * 60 * 1000L); // Safety cap: 4 hours max per session
            }
        } catch (Throwable ignored) {
        }
    }

    private void releaseWakeLock() {
        try {
            if (wakeLock != null && wakeLock.isHeld()) {
                wakeLock.release();
            }
        } catch (Throwable ignored) {
        }
    }
}
