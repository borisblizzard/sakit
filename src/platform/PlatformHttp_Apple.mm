/// @file
///
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifdef __APPLE__
#import <Foundation/Foundation.h>
#include <mutex>

#include <hltypes/harray.h>
#include <hltypes/hstream.h>
#include <hltypes/hstring.h>

#include "sakit/HttpResponse.h"
#include "sakit/sakit.h"

#include "platform/PlatformHttp.h"

// this file is compiled without ARC
@interface HttpWrapper : NSObject

@property (nonatomic) sakit::PlatformHttp::Request* request;
@property (nonatomic, strong) NSURLSessionTask* task;
@property (nonatomic) bool headersProcessed;

@end

@implementation HttpWrapper

- (instancetype)init
{
	self = [super init];
	if (self)
	{
		self.request = nullptr;
		self.task = nil;
		self.headersProcessed = false;
	}
	return self;
}

- (void)dealloc
{
	[_task release];
	[super dealloc];
}

@end

namespace sakit
{
	// the session decompresses a body that the server compressed with gzip or deflate by itself, what the headers say about the
	// compressed body is left out then
	static void _processHeaders(HttpWrapper* wrapper, NSURLResponse* _Nullable nsResponse)
	{
		wrapper.headersProcessed = true;
		HttpResponse& response = wrapper.request->response;
		NSHTTPURLResponse* nsHttpResponse = (NSHTTPURLResponse*)nsResponse;
		response.statusCode = (int)nsHttpResponse.statusCode;
		response.statusMessage = hstr([[NSHTTPURLResponse localizedStringForStatusCode:nsHttpResponse.statusCode] UTF8String]);
		bool decompressed = false;
		for (id key in nsHttpResponse.allHeaderFields)
		{
			hstr name = hstr([key UTF8String]);
			hstr value = hstr([[nsHttpResponse.allHeaderFields valueForKey:key] UTF8String]);
			if (name.lowerCased() == hstr(SAKIT_HTTP_RESPONSE_HEADER_CONTENT_ENCODING).lowerCased() && (value.trimmed().lowerCased() == "gzip" || value.trimmed().lowerCased() == "deflate"))
			{
				decompressed = true;
			}
			response.headers[name] = value;
		}
		if (decompressed)
		{
			harray<hstr> names = response.headers.keys();
			for (hstr name : names)
			{
				if (name.lowerCased() == hstr(SAKIT_HTTP_RESPONSE_HEADER_CONTENT_ENCODING).lowerCased() ||
					name.lowerCased() == hstr(SAKIT_HTTP_RESPONSE_HEADER_CONTENT_LENGTH).lowerCased())
				{
					response.headers.removeKey(name);
				}
			}
		}
		// the expected length of a decompressed body is the one of the compressed data
		wrapper.request->reportHeaders(decompressed ? -1LL : (int64_t)nsResponse.expectedContentLength);
	}

}

// one session can have several tasks, its delegate passes on what belongs to a task to the wrapper of that task
@interface HttpSessionDelegate : NSObject<NSURLSessionDataDelegate>

@property (nonatomic, strong) NSMutableDictionary* wrappers;

- (void)addWrapper:(HttpWrapper*)wrapper;
- (void)removeWrapper:(HttpWrapper*)wrapper;

@end

@implementation HttpSessionDelegate

- (instancetype)init
{
	self = [super init];
	if (self)
	{
		self.wrappers = [NSMutableDictionary dictionary];
	}
	return self;
}

- (void)dealloc
{
	[_wrappers release];
	[super dealloc];
}

- (void)addWrapper:(HttpWrapper*)wrapper
{
	@synchronized (self)
	{
		[self.wrappers setObject:wrapper forKey:[NSNumber numberWithUnsignedInteger:wrapper.task.taskIdentifier]];
	}
}

- (void)removeWrapper:(HttpWrapper*)wrapper
{
	@synchronized (self)
	{
		[self.wrappers removeObjectForKey:[NSNumber numberWithUnsignedInteger:wrapper.task.taskIdentifier]];
	}
}

// the wrapper stays alive until the callback of the session has returned, also when it is removed meanwhile
- (HttpWrapper*)_findWrapper:(NSURLSessionTask*)task
{
	HttpWrapper* result = nil;
	@synchronized (self)
	{
		result = [[[self.wrappers objectForKey:[NSNumber numberWithUnsignedInteger:task.taskIdentifier]] retain] autorelease];
	}
	return result;
}

- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task didSendBodyData:(int64_t)bytesSent
	totalBytesSent:(int64_t)totalBytesSent totalBytesExpectedToSend:(int64_t)totalBytesExpectedToSend
{
	HttpWrapper* wrapper = [self _findWrapper:task];
	if (wrapper != nil)
	{
		wrapper.request->reportUpload(totalBytesSent, totalBytesExpectedToSend);
	}
}

- (void)URLSession:(NSURLSession*)session dataTask:(NSURLSessionDataTask*)dataTask didReceiveResponse:(NSURLResponse*)response
	completionHandler:(void (^)(NSURLSessionResponseDisposition disposition))completionHandler
{
	HttpWrapper* wrapper = [self _findWrapper:dataTask];
	if (wrapper != nil)
	{
		sakit::_processHeaders(wrapper, response);
	}
	completionHandler(NSURLSessionResponseAllow);
}

- (void)URLSession:(NSURLSession*)session dataTask:(NSURLSessionDataTask*)dataTask didReceiveData:(NSData*)data
{
	HttpWrapper* wrapper = [self _findWrapper:dataTask];
	if (wrapper != nil && data.length > 0)
	{
		// written at the position of the stream, like the other platforms do it
		hstream& body = wrapper.request->response.body;
		int size = (int)data.length;
		if (body.prepareManualWriteRaw(size) == size)
		{
			[data getBytes:(unsigned char*)&body[body.position()] length:data.length];
			body.seek((int64_t)size);
		}
		wrapper.request->reportDownload(body.size());
	}
}

- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task didCompleteWithError:(NSError*)error
{
	HttpWrapper* wrapper = [self _findWrapper:task];
	if (wrapper != nil)
	{
		[self removeWrapper:wrapper];
		sakit::PlatformHttp::Request* request = wrapper.request;
		request->setCancelFunction(nullptr);
		hstr errorText;
		if (error != nil)
		{
			errorText = hstr([[error localizedDescription] UTF8String]);
			if (errorText == "")
			{
				errorText = "Request failed!";
			}
		}
		else if (!wrapper.headersProcessed)
		{
			sakit::_processHeaders(wrapper, task.response);
		}
		// the request can be gone when this returns
		request->finish(errorText);
	}
}

@end

namespace sakit
{
	// a URL session keeps its connections open for its next requests to the same server
	class _Session : public PlatformHttp::Session
	{
	public:
		NSURLSession* nsSession = nil;
		HttpSessionDelegate* nsDelegate = nil;

		_Session()
		{
			@autoreleasepool
			{
				this->nsDelegate = [[HttpSessionDelegate alloc] init];
				// the session keeps its delegate until it is invalidated
				this->nsSession = [[NSURLSession sessionWithConfiguration:[NSURLSessionConfiguration defaultSessionConfiguration]
					delegate:this->nsDelegate delegateQueue:nil] retain];
			}
		}

		~_Session() override
		{
			// tasks that still run are finished first, the session lets go of its delegate afterwards
			[this->nsSession finishTasksAndInvalidate];
			[this->nsSession release];
			[this->nsDelegate release];
		}

	};

	// the session of all requests with keep-alive
	static std::mutex sharedSessionMutex;
	static _Session* sharedSession = nullptr;

	void PlatformHttp::platformInit()
	{
	}

	void PlatformHttp::platformDestroy()
	{
		std::scoped_lock lock(sharedSessionMutex);
		delete sharedSession;
		sharedSession = nullptr;
	}

	void PlatformHttp::_start(Request* request)
	{
		@autoreleasepool
		{
			_Session* session = nullptr;
			if (request->keepAlive)
			{
				std::scoped_lock lock(sharedSessionMutex);
				if (sharedSession == nullptr)
				{
					sharedSession = new _Session();
				}
				session = sharedSession;
			}
			else
			{
				// a session of its own, its connections are closed with it
				session = new _Session();
				request->session = session;
			}
			NSMutableURLRequest* nsRequest = [[[NSMutableURLRequest alloc] init] autorelease];
			[nsRequest setURL:[NSURL URLWithString:[NSString stringWithUTF8String:request->absoluteUrl.cStr()]]];
			[nsRequest setHTTPMethod:[NSString stringWithUTF8String:request->methodName.cStr()]];
			if (request->timeout > 0.0f)
			{
				// the longest time that the request may wait for data, it takes precedence over the value of the session
				[nsRequest setTimeoutInterval:request->timeout];
			}
			for (auto const& [key, value] : request->headers)
			{
				[nsRequest setValue:[NSString stringWithUTF8String:value.cStr()] forHTTPHeaderField:[NSString stringWithUTF8String:key.cStr()]];
			}
			HttpWrapper* wrapper = [[HttpWrapper alloc] init];
			wrapper.request = request;
			if (request->body.size() == 0)
			{
				wrapper.task = [session->nsSession dataTaskWithRequest:nsRequest];
			}
			else
			{
				// the body is sent as the bytes that it consists of
				NSData* nsBody = [NSData dataWithBytes:request->body.cStr() length:request->body.size()];
				wrapper.task = [session->nsSession uploadTaskWithRequest:nsRequest fromData:nsBody];
			}
			// the wrapper keeps the task for as long as the request can be canceled
			NSURLSessionTask* task = wrapper.task;
			[session->nsDelegate addWrapper:wrapper];
			if (request->setCancelFunction([task]() { [task cancel]; }))
			{
				[task resume];
			}
			else
			{
				// canceled before it was started, the task must not report anything
				[session->nsDelegate removeWrapper:wrapper];
				[task cancel];
				request->finish("Request canceled");
			}
			// the delegate of the session keeps the wrapper until the request is done
			[wrapper release];
		}
	}

}
#endif
