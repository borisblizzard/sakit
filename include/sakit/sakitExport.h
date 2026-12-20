/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_EXPORT_H
#define SAKIT_EXPORT_H

	/// @def sakitExport
	/// @brief Macro for DLL exports/imports.
	/// @def sakitFnExport
	/// @brief Macro for function DLL exports/imports.
	#ifndef __HL_DLL__
		#define sakitExport
		#define sakitFnExport
	#else
		#ifdef _WIN32
			#ifdef SAKIT_EXPORTS
				#define sakitExport __declspec(dllexport)
				#define sakitFnExport __declspec(dllexport)
			#else
				#define sakitExport __declspec(dllimport)
				#define sakitFnExport __declspec(dllimport)
			#endif
		#else
			#define sakitExport __attribute__ ((visibility("default")))
			#define sakitFnExport __attribute__ ((visibility("default")))
		#endif
	#endif

#endif

