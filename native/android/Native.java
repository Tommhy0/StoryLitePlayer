package app.storylite.cpp;

// NativeActivity has no NDK callbacks for picker results or EditText dialogs.
// All callback implementations and player logic are in platform/android.cpp.
public final class Native extends android.app.NativeActivity
        implements Runnable, android.content.DialogInterface.OnClickListener {
    @Override protected native void onActivityResult(int request, int result, android.content.Intent data);
    @Override public native void run();
    @Override public native void onClick(android.content.DialogInterface dialog, int which);
}