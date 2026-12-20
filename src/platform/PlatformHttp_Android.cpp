/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifdef __ANDROID__
#define __NATIVE_INTERFACE_CLASS "com/sakit/NativeInterface"
#include <algorithm>
#include <jni.h>

#include <hltypes/harray.h>
#include <hltypes/hmap.h>
#include <hltypes/hplatform_AndroidJni.h>
#include <hltypes/hstream.h>
#include <hltypes/hstring.h>

#include "sakit/HttpResponse.h"

#include "platform/PlatformHttp.h"

namespace sakit
{
	// the Java side knows a request by the address of its object, which stays valid until the Java side has reported the end

	void JNICALL _JNI_onExecuteHeaders(JNIEnv* env, jclass classe, jlong jHandle, jint jStatusCode, jstring jStatusMessage,
		jobjectArray jHeaderKeys, jobjectArray jHeaderValues, jlong jExpectedSize)
	{
		PlatformHttp::Request* request = (PlatformHttp::Request*)jHandle;
		request->response.statusCode = (int)jStatusCode;
		request->response.statusMessage = _JSTR_TO_HSTR(jStatusMessage);
		harray<hstr> headerKeys = _JSTR_ARRAY_TO_HSTR_ARRAY(jHeaderKeys);
		harray<hstr> headerValues = _JSTR_ARRAY_TO_HSTR_ARRAY(jHeaderValues);
		request->response.headers.inject(headerKeys, headerValues);
		request->reportHeaders((int64_t)jExpectedSize);
	}

	void JNICALL _JNI_onExecuteData(JNIEnv* env, jclass classe, jlong jHandle, jbyteArray jData, jint jCount)
	{
		PlatformHttp::Request* request = (PlatformHttp::Request*)jHandle;
		hstream& body = request->response.body;
		// the body is binary data, it is copied from the Java array directly into the stream
		int count = (int)jCount;
		if (count > 0 && body.prepareManualWriteRaw(count) == count)
		{
			env->GetByteArrayRegion(jData, 0, count, (jbyte*)&body[body.position()]);
			body.seek((int64_t)count);
		}
		request->reportDownload(body.size());
	}

	void JNICALL _JNI_onExecuteUploadProgress(JNIEnv* env, jclass classe, jlong jHandle, jlong jSentSize, jlong jBodySize)
	{
		PlatformHttp::Request* request = (PlatformHttp::Request*)jHandle;
		request->reportUpload((int64_t)jSentSize, (int64_t)jBodySize);
	}

	void JNICALL _JNI_onExecuteFinished(JNIEnv* env, jclass classe, jlong jHandle, jstring jError)
	{
		PlatformHttp::Request* request = (PlatformHttp::Request*)jHandle;
		request->setCancelFunction(nullptr);
		request->finish(_JSTR_TO_HSTR(jError));
	}

	static JNINativeMethod _jniMethods[] =
	{
		{"onExecuteHeaders",		_JARGS(_JVOID, _JLONG _JINT _JSTR _JARR(_JSTR) _JARR(_JSTR) _JLONG),	(void*)&_JNI_onExecuteHeaders			},
		{"onExecuteData",			_JARGS(_JVOID, _JLONG _JARR(_JBYTE) _JINT),								(void*)&_JNI_onExecuteData				},
		{"onExecuteUploadProgress",	_JARGS(_JVOID, _JLONG _JLONG _JLONG),									(void*)&_JNI_onExecuteUploadProgress	},
		{"onExecuteFinished",		_JARGS(_JVOID, _JLONG _JSTR),											(void*)&_JNI_onExecuteFinished			}
	};

	void PlatformHttp::platformInit()
	{
		HL_ANDROID_GET_NATIVE_INTERFACE_CLASS(classNativeInterface);
		env->RegisterNatives(classNativeInterface, _jniMethods, sizeof(_jniMethods) / sizeof(_jniMethods[0]));
		env->PopLocalFrame(nullptr);
	}

	void PlatformHttp::platformDestroy()
	{
	}

	// makes the Java side stop executing a request, it then reports the request as failed
	static void _platformCancel(jlong jHandle)
	{
		HL_ANDROID_GET_NATIVE_INTERFACE_METHOD(classNativeInterface, methodCancel, "cancel", _JARGS(_JVOID, _JLONG));
		env->CallStaticVoidMethod(classNativeInterface, methodCancel, jHandle);
		env->PopLocalFrame(nullptr);
	}

	void PlatformHttp::_start(Request* request)
	{
		jlong jHandle = (jlong)request;
		if (!request->setCancelFunction([jHandle]() { _platformCancel(jHandle); }))
		{
			request->finish("Request canceled");
			return;
		}
		HL_ANDROID_GET_NATIVE_INTERFACE_CLASS(classNativeInterface);
		jclass classString = env->FindClass("java/lang/String");
		int headersSize = request->headers.size();
		jobjectArray jHeaderKeys = env->NewObjectArray(headersSize, classString, nullptr);
		jobjectArray jHeaderValues = env->NewObjectArray(headersSize, classString, nullptr);
		int index = 0;
		for (auto const& [key, value] : request->headers)
		{
			env->SetObjectArrayElement(jHeaderKeys, index, env->NewStringUTF(key.cStr()));
			env->SetObjectArrayElement(jHeaderValues, index, env->NewStringUTF(value.cStr()));
			index++;
		}
		jmethodID methodExecute = env->GetStaticMethodID(classNativeInterface, "executeAsync",
			_JARGS(_JBOOL, _JLONG _JSTR _JSTR _JARR(_JBYTE) _JARR(_JSTR) _JARR(_JSTR) _JINT _JBOOL _JBOOL _JBOOL));
		jstring jMethod = env->NewStringUTF(request->methodName.cStr());
		jstring jUrl = env->NewStringUTF(request->absoluteUrl.cStr());
		// the body is passed as the bytes that it consists of, a Java string would change them
		int bodySize = request->body.size();
		jbyteArray jBody = env->NewByteArray(bodySize);
		if (bodySize > 0)
		{
			env->SetByteArrayRegion(jBody, 0, bodySize, (const jbyte*)request->body.cStr());
		}
		// milliseconds, 0 means that the Java side does not limit the time
		jint jTimeout = 0;
		if (request->timeout > 0.0f)
		{
			jTimeout = (jint)std::max((int)(request->timeout * 1000.0f), 1);
		}
		bool started = (env->CallStaticBooleanMethod(classNativeInterface, methodExecute, jHandle, jMethod, jUrl, jBody,
			jHeaderKeys, jHeaderValues, jTimeout, request->reportUploadProgress ? JNI_TRUE : JNI_FALSE,
			request->keepAlive ? JNI_TRUE : JNI_FALSE, request->gzip ? JNI_TRUE : JNI_FALSE) != JNI_FALSE);
		if (env->ExceptionCheck())
		{
			env->ExceptionClear();
			started = false;
		}
		env->PopLocalFrame(nullptr);
		// without a thread of the Java side nothing would report the end of the request
		if (!started)
		{
			request->setCancelFunction(nullptr);
			request->finish("Request could not be started!");
		}
	}

}
#endif
