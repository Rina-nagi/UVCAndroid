package com.serenegiant.usb;

public final class UsbAudioStream implements AutoCloseable {
    static {
        System.loadLibrary("usb1.0");
        System.loadLibrary("pikapo-usb-audio");
    }
    public static final class OpenFailure extends Exception {
        public final String step;
        public final String error;
        OpenFailure(String step, String error) { this.step = step; this.error = error; }
    }
    private long handle;
    public UsbAudioStream(int fd, int control, int streaming, int alternate, int endpoint,
            int packetBytes, int rate, int channels, boolean frequency) throws OpenFailure {
        long[] opened = nativeOpen(fd, control, streaming, alternate, endpoint, packetBytes, rate, channels, frequency);
        if (opened[0] == 0) {
            String[] steps = {"开连接", "卸驱动领接口", "切备用设置", "设频", "发传输"};
            throw new OpenFailure(steps[(int)opened[1]], nativeError((int)opened[2]));
        }
        handle = opened[0];
    }
    public int read(byte[] buffer) { return nativeRead(handle, buffer); }
    public long[] statistics() { return nativeStatistics(handle); }
    @Override public void close() {
        if (handle != 0) {
            long current = handle;
            handle = 0;
            nativeClose(current);
        }
    }
    private static native long[] nativeOpen(int fd, int control, int streaming, int alternate,
        int endpoint, int packetBytes, int rate, int channels, boolean frequency);
    private static native int nativeRead(long handle, byte[] buffer);
    private static native long[] nativeStatistics(long handle);
    private static native void nativeClose(long handle);
    private static native String nativeError(int error);
}
