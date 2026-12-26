#pragma once

#include <fltKernel.h>

namespace mimo {

    namespace trace {

        namespace processes {

            __declspec(code_seg("INIT"))
            void Create();

            NTSTATUS FormatName(_In_opt_ const FLT_CALLBACK_DATA* pData, _Inout_ UNICODE_STRING* pName);

        }

    }

}
