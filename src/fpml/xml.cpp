// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "common/datetime_macros.h"
#include "detail.h"

#include <libxml/xmlIO.h>

#include <climits>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace
{
template <class T, void (*Free)(T*)> struct deleter
{
    void operator()(T* value) const { Free(value); }
};
using parser = std::unique_ptr<xmlParserCtxt, deleter<xmlParserCtxt, xmlFreeParserCtxt>>;

xmlParserErrors deny_resource(
    void*, const char*, const char*, xmlResourceType, xmlParserInputFlags, xmlParserInput** out)
{
    *out = nullptr;
    return XML_IO_ENOENT;
}

struct error_sink
{
    std::vector<std::string>* errors_;
    bool                      dropped_ = false;
};

void xml_error(void* context, const xmlError* error) noexcept
{
    if (!error || error->level < XML_ERR_ERROR)
    {
        return;
    }
    auto& sink = *static_cast<error_sink*>(context);
    try
    {
        if (sink.errors_->size() < 100)
        {
            sink.errors_->push_back(error->message ? error->message : "XML error");
        }
    }
    catch (...)
    {
        sink.dropped_ = true;
    }
}
}  // namespace

namespace datetime::fpml::detail
{
std::unique_ptr<xmlDoc, doc_deleter> parse_xml(std::string_view xml, std::size_t max_bytes)
{
    DATETIME_CHECK_VALUE(!xml.empty() && xml.size() <= max_bytes && xml.size() <= INT_MAX,
        "FpML XML exceeds configured resource limits");
    parser context(xmlNewParserCtxt());
    if (!context)
    {
        throw std::bad_alloc();
    }
    std::vector<std::string> errors;
    error_sink               sink{&errors};
    xmlCtxtSetErrorHandler(context.get(), xml_error, &sink);
    xmlCtxtSetResourceLoader(context.get(), deny_resource, nullptr);
    std::unique_ptr<xmlDoc, doc_deleter> doc(xmlCtxtReadMemory(context.get(),
        xml.data(),
        static_cast<int>(xml.size()),
        "document.xml",
        nullptr,
        static_cast<int>(static_cast<unsigned>(XML_PARSE_NONET) |
                         static_cast<unsigned>(XML_PARSE_NO_XXE) |
                         static_cast<unsigned>(XML_PARSE_BIG_LINES))));
    DATETIME_CHECK_VALUE(doc && errors.empty() && !sink.dropped_,
        "Malformed FpML XML: {}",
        errors.empty() ? "parse failed" : errors.front());
    DATETIME_CHECK_VALUE(!doc->intSubset && !doc->extSubset, "FpML XML must not contain a DTD");
    return doc;
}
}  // namespace datetime::fpml::detail
