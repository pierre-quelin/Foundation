-keep class com.pierrequelin.foundation.AndroidTlsBridgeHelper {
    public boolean isReady();
    public boolean open(int, java.lang.String, int, java.lang.String, boolean);
    public void close();
    public boolean sendLine(java.lang.String);
    public java.lang.String readLine();
    public java.lang.String localSha256Fingerprint();
    public java.lang.String lastPeerFingerprint();
}
