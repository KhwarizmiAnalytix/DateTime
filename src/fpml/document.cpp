// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "common/datetime_macros.h"
#include "detail.h"

#include <libxml/xmlIO.h>
#include <libxml/xmlschemas.h>

#include <climits>
#include <cstring>
#include <utility>

namespace datetime::fpml
{
namespace
{
#include "embedded_schemas.inc"

template <class T, void (*Free)(T*)> struct deleter
{
    void operator()(T* value) const { Free(value); }
};
using parser = std::unique_ptr<xmlParserCtxt, deleter<xmlParserCtxt, xmlFreeParserCtxt>>;
using schema_parser =
    std::unique_ptr<xmlSchemaParserCtxt, deleter<xmlSchemaParserCtxt, xmlSchemaFreeParserCtxt>>;
using schema_type = std::unique_ptr<xmlSchema, deleter<xmlSchema, xmlSchemaFree>>;
using schema_validator =
    std::unique_ptr<xmlSchemaValidCtxt, deleter<xmlSchemaValidCtxt, xmlSchemaFreeValidCtxt>>;

// libxml2 2.15 does not propagate per-context resource loaders to every nested
// schema parser. Register only our private, immutable URI scheme; document XML
// still uses its own deny-all loader. No caller-supplied path is opened here.
struct embedded_input
{
    std::string_view remaining_;
};
int embedded_match(const char* url)
{
    return url && std::string_view(url).starts_with("fpml513:///");
}
void* embedded_open(const char* url) noexcept
{
    try
    {
        if (!embedded_match(url))
        {
            return nullptr;
        }
        const auto found = embedded_schemas().find(std::string(std::string_view(url).substr(11)));
        if (found == embedded_schemas().end())
        {
            return nullptr;
        }
        return new embedded_input{found->second};
    }
    catch (...)
    {
        return nullptr;
    }
}
int embedded_read(void* context, char* buffer, int length)
{
    auto& input = *static_cast<embedded_input*>(context);
    if (length <= 0)
    {
        return 0;
    }
    const auto count = std::min(input.remaining_.size(), static_cast<std::size_t>(length));
    std::memcpy(buffer, input.remaining_.data(), count);
    input.remaining_.remove_prefix(count);
    return static_cast<int>(count);
}
int embedded_close(void* context)
{
    delete static_cast<embedded_input*>(context);
    return 0;
}

xmlParserErrors deny_resource(
    void*, const char*, const char*, xmlResourceType, xmlParserInputFlags, xmlParserInput** out)
{
    *out = nullptr;
    return XML_IO_ENOENT;
}
xmlParserErrors schema_resource(
    void*, const char* url, const char*, xmlResourceType, xmlParserInputFlags, xmlParserInput** out)
{
    *out                              = nullptr;
    constexpr std::string_view prefix = "fpml513:///";
    const std::string_view     input  = url ? url : "";
    if (!input.starts_with(prefix))
    {
        return XML_IO_ENOENT;
    }
    const auto found = embedded_schemas().find(std::string(input.substr(prefix.size())));
    if (found == embedded_schemas().end())
    {
        return XML_IO_ENOENT;
    }
    *out = xmlNewInputFromMemory(
        url, found->second.data(), found->second.size(), static_cast<xmlParserInputFlags>(0));
    return *out ? XML_ERR_OK : XML_ERR_NO_MEMORY;
}
// libxml2 error callback target. dropped_ records an error that could not be
// stored, so callers still treat the input as failed.
struct error_sink
{
    std::vector<diagnostic>* errors_;
    bool                     dropped_ = false;
};
void xml_error(void* context, const xmlError* error) noexcept
{
    if (!error || error->level < XML_ERR_ERROR)
    {
        return;
    }
    auto& sink = *static_cast<error_sink*>(context);
    // Never let an exception unwind through a C callback.
    try
    {
        if (sink.errors_->size() < 100)
        {
            sink.errors_->push_back({validation_layer::XML,
                "xml",
                "",
                error->message ? error->message : "XML error",
                error->line});
        }
    }
    catch (...)
    {
        sink.dropped_ = true;
    }
}
const schema_type& schema()
{
    static const schema_type compiled = []
    {
        DATETIME_CHECK(xmlRegisterInputCallbacks(
                           embedded_match, embedded_open, embedded_read, embedded_close) >= 0,
            "Cannot register embedded FpML schema resources");
        schema_parser context(xmlSchemaNewParserCtxt("fpml513:///fpml-main-5-13.xsd"));
        if (!context)
        {
            throw std::bad_alloc();
        }
        std::vector<diagnostic> errors;
        error_sink              sink{&errors};
        xmlSchemaSetParserStructuredErrors(context.get(), xml_error, &sink);
        xmlSchemaSetResourceLoader(context.get(), schema_resource, nullptr);
        schema_type result(xmlSchemaParse(context.get()));
        DATETIME_CHECK(result,
            "Cannot compile embedded FpML 5.13 schemas: {}",
            errors.empty() ? "unknown error" : errors.front().message_);
        return result;
    }();
    return compiled;
}
}  // namespace

struct document::impl
{
    detail::state state_;
};

document::document(std::string_view xml, read_options options)
{
    DATETIME_CHECK_VALUE(options.max_nodes_ != 0 && options.max_periods_ != 0,
        "FpML XML exceeds configured resource limits");
    auto data             = std::make_shared<impl>();
    data->state_.xml_     = detail::parse_xml(xml, options.max_xml_bytes_);
    data->state_.options_ = std::move(options);
    const auto* root      = xmlDocGetRootElement(data->state_.xml_.get());
    DATETIME_CHECK_VALUE(
        root && root->ns && root->ns->href &&
            detail::confirmation_namespace == reinterpret_cast<const char*>(root->ns->href) &&
            detail::attribute(root, "fpmlVersion") == "5-13",
        "Expected FpML 5.13 Confirmation namespace and fpmlVersion");
    std::vector<const xmlNode*> pending{root};
    while (!pending.empty())
    {
        const auto* node = pending.back();
        pending.pop_back();
        data->state_.nodes_.push_back(node);
        DATETIME_CHECK_VALUE(data->state_.nodes_.size() <= data->state_.options_.max_nodes_,
            "FpML XML exceeds node limit");
        const auto id = detail::attribute(node, "id");
        if (!id.empty() && !data->state_.ids_.emplace(id, node).second)
        {
            data->state_.reference_errors_.push_back(detail::problem(
                validation_layer::REFERENCES, "duplicate-id", node, "Duplicate XML ID: " + id));
        }
        for (const auto* nested = node->children; nested; nested = nested->next)
        {
            if (nested->type == XML_ELEMENT_NODE)
            {
                pending.push_back(nested);
            }
        }
    }
    for (const auto* node : data->state_.nodes_)
    {
        const auto href = detail::attribute(node, "href");
        if (!href.empty() && !data->state_.ids_.contains(href))
        {
            data->state_.reference_errors_.push_back(detail::problem(validation_layer::REFERENCES,
                "unresolved-reference",
                node,
                "Unresolved same-document reference: " + href));
        }
    }
    impl_ = std::move(data);
}
document::~document() = default;

validation_report document::validate() const
{
    if (!impl_)
    {
        DATETIME_THROW_LOGIC("Moved-from FpML document");
    }
    validation_report result;
    // Validation can populate ID tables; keep the indexed input immutable.
    std::unique_ptr<xmlDoc, detail::doc_deleter> copy(xmlCopyDoc(impl_->state_.xml_.get(), 1));
    if (!copy)
    {
        throw std::bad_alloc();
    }
    schema_validator context(xmlSchemaNewValidCtxt(schema().get()));
    if (!context)
    {
        throw std::bad_alloc();
    }
    error_sink sink{&result.diagnostics_};
    xmlSchemaSetValidStructuredErrors(context.get(), xml_error, &sink);
    const auto status    = xmlSchemaValidateDoc(context.get(), copy.get());
    result.schema_valid_ = status == 0 && !sink.dropped_;
    for (auto& error : result.diagnostics_)
    {
        error.layer_   = validation_layer::SCHEMA;
        error.rule_id_ = "xsd";
    }
    if (status < 0 && result.diagnostics_.empty())
    {
        result.diagnostics_.push_back(
            {validation_layer::SCHEMA, "xsd-engine", "", "Internal schema validation failure", 0});
    }
    result.diagnostics_.insert(result.diagnostics_.end(),
        impl_->state_.reference_errors_.begin(),
        impl_->state_.reference_errors_.end());
    if (result.schema_valid_)
    {
        detail::business_rules(impl_->state_, result);
    }
    return result;
}

std::vector<swap_leg> document::read_swap_legs() const
{
    const auto report = validate();
    DATETIME_CHECK_VALUE(report.schema_valid_ && report.diagnostics_.empty(),
        "FpML validation failed: {}",
        report.diagnostics_.empty()
            ? std::string("XSD invalid")
            : report.diagnostics_.front().rule_id_ + ": " + report.diagnostics_.front().message_);
    return detail::read_legs(impl_->state_);
}
}  // namespace datetime::fpml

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
    std::vector<diagnostic> errors;
    error_sink              sink{&errors};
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
        errors.empty() ? "parse failed" : errors.front().message_);
    DATETIME_CHECK_VALUE(!doc->intSubset && !doc->extSubset, "FpML XML must not contain a DTD");
    return doc;
}
const xmlNode* resolve(const state& state, const xmlNode* reference, std::string_view expected)
{
    DATETIME_CHECK_VALUE(reference, "Missing FpML reference");
    const auto found = state.ids_.find(attribute(reference, "href"));
    DATETIME_CHECK_VALUE(
        found != state.ids_.end() && (expected.empty() || named(found->second, expected)),
        "Unresolved or wrong-type FpML reference");
    return found->second;
}
}  // namespace datetime::fpml::detail
