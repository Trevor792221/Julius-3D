package com.github.bvschaik.julius;

import android.content.ContentResolver;
import android.content.ContentValues;
import android.content.Intent;
import android.net.Uri;
import android.os.Build;
import android.os.Environment;
import android.os.ParcelFileDescriptor;
import android.provider.MediaStore;
import android.util.Log;

/**
 * Puts screenshots where the gallery app finds them (Pictures/Caesar 3), and shares them. Needs no permission,
 * but only works since Android 10: before that the game saves them in its own folder.
 */
public class Gallery {
    private static final String FOLDER = Environment.DIRECTORY_PICTURES + "/Caesar 3";

    private static Uri current;

    /** Starts a new picture; returns the file descriptor to write to, or 0 */
    @SuppressWarnings("unused")
    public static int open(JuliusMainActivity activity, String name) {
        current = null;
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.Q) {
            return 0;
        }
        try {
            ContentValues values = new ContentValues();
            values.put(MediaStore.Images.Media.DISPLAY_NAME, name);
            values.put(MediaStore.Images.Media.MIME_TYPE, "image/png");
            values.put(MediaStore.Images.Media.RELATIVE_PATH, FOLDER);
            values.put(MediaStore.Images.Media.IS_PENDING, 1); // hidden until it is complete
            ContentResolver resolver = activity.getContentResolver();
            current = resolver.insert(MediaStore.Images.Media.getContentUri(MediaStore.VOLUME_EXTERNAL_PRIMARY), values);
            if (current == null) {
                return 0;
            }
            ParcelFileDescriptor file = resolver.openFileDescriptor(current, "w");
            if (file != null) {
                return file.detachFd();
            }
        } catch (Exception e) {
            Log.e("julius", "Error in Gallery.open: " + e);
        }
        finish(activity, false);
        return 0;
    }

    /** The picture is complete, or it is to be thrown away */
    @SuppressWarnings("unused")
    public static boolean finish(JuliusMainActivity activity, boolean keep) {
        if (current == null || Build.VERSION.SDK_INT < Build.VERSION_CODES.Q) {
            return false;
        }
        try {
            ContentResolver resolver = activity.getContentResolver();
            if (keep) {
                ContentValues values = new ContentValues();
                values.put(MediaStore.Images.Media.IS_PENDING, 0);
                return resolver.update(current, values, null, null) > 0;
            }
            resolver.delete(current, null, null);
        } catch (Exception e) {
            Log.e("julius", "Error in Gallery.finish: " + e);
        }
        current = null;
        return false;
    }

    /** Lets the player send the last picture to another app */
    @SuppressWarnings("unused")
    public static boolean share(JuliusMainActivity activity) {
        final Uri picture = current;
        if (picture == null) {
            return false;
        }
        activity.runOnUiThread(() -> {
            try {
                Intent send = new Intent(Intent.ACTION_SEND);
                send.setType("image/png");
                send.putExtra(Intent.EXTRA_STREAM, picture);
                send.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
                activity.startActivity(Intent.createChooser(send, null));
            } catch (Exception e) {
                Log.e("julius", "Error in Gallery.share: " + e);
            }
        });
        return true;
    }
}
