package com.sakit;

import android.Manifest;
import android.app.Activity;
import android.content.pm.PackageManager;
import android.net.InetAddresses;
import android.os.Build;

import java.io.BufferedInputStream;
import java.io.BufferedOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.io.PushbackInputStream;
import java.net.HttpURLConnection;
import java.net.InetAddress;
import java.net.URI;
import java.net.URL;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.zip.GZIPInputStream;

public class NativeInterface
{
	protected static final String LOG_TAG = "sakit";
	protected static final int BUFFER_SIZE = 1024 * 16;
	protected static final int PERMISSION_CODE_LOCAL_NETWORK = 0x5A17;

	// what cancel() needs to stop a request that is being executed
	protected static class RequestState
	{
		public volatile HttpURLConnection connection = null;
		public volatile boolean canceled = false;

	}

	protected static final HashMap<Long, RequestState> requestStates = new HashMap<>();
	protected static final AtomicBoolean localNetworkPermissionRequested = new AtomicBoolean(false);

	public static native void onExecuteHeaders(long handle, int statusCode, String statusMessage, String[] headerKeys, String[] headerValues, long expectedSize);
	public static native void onExecuteData(long handle, byte[] data, int count);
	public static native void onExecuteUploadProgress(long handle, long sentSize, long bodySize);
	// an empty error means that the response is complete
	public static native void onExecuteFinished(long handle, String error);

	// false if the request could not be started, nothing is reported for it then
	public static boolean executeAsync(long handle, String method, String urlString, byte[] body, String[] headerKeys, String[] headerValues,
		int timeout, boolean reportUploadProgress, boolean keepAlive, boolean gzip)
	{
		// registered before the thread starts, the request can be canceled as soon as this call returns
		RequestState state = NativeInterface._registerRequest(handle);
		try
		{
			new Thread(() -> NativeInterface._execute(handle, state, method, urlString, body, headerKeys, headerValues, timeout, reportUploadProgress, keepAlive, gzip)).start();
			return true;
		}
		catch (Throwable e)
		{
			NativeInterface._unregisterRequest(handle);
			android.util.Log.e(LOG_TAG, e.toString());
		}
		return false;
	}

	// stops a request that is being executed, its thread then reports it as failed
	public static void cancel(long handle)
	{
		final RequestState state;
		synchronized (requestStates)
		{
			state = requestStates.get(handle);
		}
		if (state == null)
		{
			return;
		}
		state.canceled = true;
		// not on the thread of the caller, this has to return at once whatever the connection is doing
		new Thread(() ->
		{
			HttpURLConnection connection = state.connection;
			if (connection != null)
			{
				connection.disconnect();
			}
		}).start();
	}

	protected static void _execute(long handle, RequestState state, String method, String urlString, byte[] body, String[] headerKeys, String[] headerValues,
		int timeout, boolean reportUploadProgress, boolean keepAlive, boolean gzip)
	{
		String error = "";
		try
		{
			NativeInterface._executeInternal(handle, state, method, urlString, body, headerKeys, headerValues, timeout, reportUploadProgress, keepAlive, gzip);
		}
		// an OutOfMemoryError as well: the native side waits for the end of every request
		catch (Throwable e)
		{
			if (!state.canceled)
			{
				android.util.Log.e(LOG_TAG, e.toString());
			}
			error = e.toString();
		}
		finally
		{
			NativeInterface._unregisterRequest(handle);
		}
		// the last call for the request, the native side deletes the request after it
		NativeInterface.onExecuteFinished(handle, error);
	}

	protected static void _executeInternal(long handle, RequestState state, String method, String urlString, byte[] body, String[] headerKeys, String[] headerValues,
		int timeout, boolean reportUploadProgress, boolean keepAlive, boolean gzip) throws Exception
	{
		HttpURLConnection connection = null;
		// the connection goes back to the pool of the system when the response was read completely and its stream is closed,
		// disconnect() would close it
		boolean reusable = false;
		try
		{
			// send
			URL url = new URI(urlString).toURL();
			NativeInterface._requestLocalNetworkPermission(url.getHost());
			connection = (HttpURLConnection)url.openConnection();
			state.connection = connection;
			NativeInterface._checkCanceled(state);
			// milliseconds, the longest time that connecting and every wait for data may take, 0 means no limit
			connection.setConnectTimeout(timeout);
			connection.setReadTimeout(timeout);
			connection.setRequestMethod(method);
			for (int i = 0; i < headerKeys.length; i++)
			{
				connection.setRequestProperty(headerKeys[i], headerValues[i]);
			}
			if (body.length > 0)
			{
				connection.setDoOutput(true);
				if (reportUploadProgress)
				{
					// without a fixed length the connection collects the whole body before it sends any of it
					connection.setFixedLengthStreamingMode(body.length);
					OutputStream output = connection.getOutputStream();
					int sentSize = 0;
					while (sentSize < body.length)
					{
						int count = Math.min(BUFFER_SIZE, body.length - sentSize);
						output.write(body, sentSize, count);
						output.flush();
						sentSize += count;
						NativeInterface._checkCanceled(state);
						NativeInterface.onExecuteUploadProgress(handle, sentSize, body.length);
					}
				}
				else
				{
					OutputStream output = new BufferedOutputStream(connection.getOutputStream());
					output.write(body);
					output.flush();
				}
			}
			// receive headers
			int statusCode = connection.getResponseCode();
			String statusMessage = connection.getResponseMessage();
			NativeInterface._checkCanceled(state);
			// the request asked for gzip itself, so the connection does not decompress: a body compressed with gzip is decompressed
			// here, and what the headers say about the compressed body is left out
			boolean decompress = (gzip && NativeInterface._isGzip(connection.getContentEncoding()));
			ArrayList<String> responseKeys = new ArrayList<>();
			ArrayList<String> responseValues = new ArrayList<>();
			for (Map.Entry<String, List<String>> entry : connection.getHeaderFields().entrySet())
			{
				// the status line comes without a name
				String key = entry.getKey();
				if (key != null && (!decompress || (!key.equalsIgnoreCase("Content-Encoding") && !key.equalsIgnoreCase("Content-Length"))))
				{
					responseKeys.add(key);
					responseValues.add(String.join(", ", entry.getValue()));
				}
			}
			long expectedSize = (decompress ? -1 : connection.getContentLengthLong());
			NativeInterface.onExecuteHeaders(handle, statusCode, (statusMessage != null ? statusMessage : ""), responseKeys.toArray(new String[0]),
				responseValues.toArray(new String[0]), expectedSize);
			// receive, the body is binary data; an error status without a body has no stream
			InputStream inputStream = (statusCode < 400 ? connection.getInputStream() : connection.getErrorStream());
			if (inputStream != null)
			{
				BufferedInputStream reader = new BufferedInputStream(inputStream);
				InputStream source = (decompress ? NativeInterface._makeGzipStream(reader) : reader);
				byte[] buffer = new byte[BUFFER_SIZE];
				while (true)
				{
					int readCount = source.read(buffer, 0, buffer.length);
					// a connection that cancel() has closed can look like one that has reached the end of its data
					NativeInterface._checkCanceled(state);
					if (readCount <= 0)
					{
						break;
					}
					NativeInterface.onExecuteData(handle, buffer, readCount);
				}
				if (decompress)
				{
					// the end of the compressed data can come before the end of the response, the connection is only used again when the
					// response was read to its end
					while (reader.read(buffer, 0, buffer.length) > 0)
					{
						NativeInterface._checkCanceled(state);
					}
				}
				source.close();
			}
			reusable = keepAlive;
		}
		finally
		{
			if (connection != null && !reusable)
			{
				connection.disconnect();
			}
		}
	}

	protected static RequestState _registerRequest(long handle)
	{
		RequestState state = new RequestState();
		synchronized (requestStates)
		{
			requestStates.put(handle, state);
		}
		return state;
	}

	protected static void _unregisterRequest(long handle)
	{
		synchronized (requestStates)
		{
			requestStates.remove(handle);
		}
	}

	protected static void _checkCanceled(RequestState state) throws IOException
	{
		if (state.canceled)
		{
			throw new IOException("Request canceled");
		}
	}

	protected static boolean _isGzip(String contentEncoding)
	{
		if (contentEncoding == null)
		{
			return false;
		}
		String encoding = contentEncoding.trim();
		return (encoding.equalsIgnoreCase("gzip") || encoding.equalsIgnoreCase("x-gzip"));
	}

	// GZIPInputStream reads the header of the compressed data at once, so an empty body (Head, 204, 304) stays as it is
	protected static InputStream _makeGzipStream(InputStream stream) throws IOException
	{
		PushbackInputStream pushback = new PushbackInputStream(stream, 1);
		int first = pushback.read();
		if (first < 0)
		{
			return pushback;
		}
		pushback.unread(first);
		return new GZIPInputStream(pushback);
	}

	// Android 17 blocks the local network for an application that targets it until the user allows "Nearby devices", the request
	// that asks for it goes on without waiting for the answer
	protected static void _requestLocalNetworkPermission(String host)
	{
		if (Build.VERSION.SDK_INT < Build.VERSION_CODES.CINNAMON_BUN)
		{
			return;
		}
		// a URL has an IPv6 address in brackets
		String address = (host.startsWith("[") && host.endsWith("]") ? host.substring(1, host.length() - 1) : host);
		// names are not resolved here, a .local name is resolved through mDNS, which needs the permission itself
		boolean local = (address.toLowerCase(Locale.ROOT).endsWith(".local") ||
			(InetAddresses.isNumericAddress(address) && NativeInterface._isLocalNetworkAddress(InetAddresses.parseNumericAddress(address))));
		Activity activity = com.hltypes.NativeInterface.activity;
		if (!local || activity == null || activity.checkSelfPermission(Manifest.permission.ACCESS_LOCAL_NETWORK) == PackageManager.PERMISSION_GRANTED)
		{
			return;
		}
		// once per run, the requests that follow while the dialog is shown would ask again
		if (NativeInterface.localNetworkPermissionRequested.compareAndSet(false, true))
		{
			activity.runOnUiThread(() -> activity.requestPermissions(new String[]{Manifest.permission.ACCESS_LOCAL_NETWORK},
				NativeInterface.PERMISSION_CODE_LOCAL_NETWORK));
		}
	}

	// Android's local network without the multicast and broadcast addresses, which an HTTP connection cannot go to
	protected static boolean _isLocalNetworkAddress(InetAddress address)
	{
		if (address.isSiteLocalAddress() || address.isLinkLocalAddress())
		{
			return true;
		}
		// 100.64.0.0/10, the address space of carrier-grade NAT
		byte[] bytes = address.getAddress();
		return (bytes.length == 4 && (bytes[0] & 0xFF) == 100 && (bytes[1] & 0xC0) == 64);
	}

}
