package com.serenegiant.usb;

/** A per-camera reader whose snapshots never enter camera/USB locks or dereference the camera. */
public final class UVCStreamStatistics {
    private volatile Sample current;

    void replace(long retainedPointer) {
        current = retainedPointer == 0 ? null : new Sample(retainedPointer);
    }

    public long[] read() {
        Sample sample = current;
        return sample == null ? null : sample.read(sample.pointer);
    }

    private static final class Sample {
        private final long pointer;

        private Sample(long retainedPointer) { pointer = retainedPointer; }

        private native long[] read(long pointer);
        private native void release(long pointer);

        @Override protected void finalize() throws Throwable {
            try { release(pointer); } finally { super.finalize(); }
        }
    }
}
