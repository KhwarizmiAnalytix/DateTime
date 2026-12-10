// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SRC_FPML_DETAIL_H
#define DATETIME_SRC_FPML_DETAIL_H
#include "common/datetime_macros.h"
#include "fpml/conventions.h"
#include "fpml/document.h"

#include <libxml/parser.h>
#include <libxml/tree.h>

#include <map>
#include <stdexcept>
#include <string_view>

namespace datetime::fpml::detail
{
inline constexpr std::string_view confirmation_namespace =
    "http://www.fpml.org/FpML-5/confirmation";
inline bool named(const xmlNode* node, std::string_view name)
{
    return node && node->type == XML_ELEMENT_NODE && node->ns && node->ns->href &&
           confirmation_namespace == reinterpret_cast<const char*>(node->ns->href) &&
           name == reinterpret_cast<const char*>(node->name);
}
inline const xmlNode* child(const xmlNode* node, std::string_view name)
{
    if (node)
    {
        for (auto* p = node->children; p; p = p->next)
        {
            if (named(p, name))
            {
                return p;
            }
        }
    }
    return nullptr;
}
inline const xmlNode* path(const xmlNode* node, std::string_view expression)
{
    const auto  slash = expression.find('/');
    const auto* next  = child(node, expression.substr(0, slash));
    return slash == std::string_view::npos ? next : path(next, expression.substr(slash + 1));
}
inline const xmlNode* required(const xmlNode* node, std::string_view expression)
{
    const auto* result = path(node, expression);
    DATETIME_CHECK_VALUE(!(!result), "Missing FpML field: {}", expression);
    return result;
}
inline std::string content(const xmlNode* node)
{
    if (!node)
    {
        return {};
    }
    auto* raw = xmlNodeGetContent(node);
    if (!raw)
    {
        return {};
    }
    std::string result(reinterpret_cast<const char*>(raw));
    xmlFree(raw);
    const auto first = result.find_first_not_of(" \r\n\t");
    const auto last  = result.find_last_not_of(" \r\n\t");
    return first == std::string::npos ? std::string{} : result.substr(first, last - first + 1);
}
inline std::string value(const xmlNode* node, std::string_view expression)
{
    return content(path(node, expression));
}
inline std::string attribute(const xmlNode* node, const char* name)
{
    auto* raw = node ? xmlGetNoNsProp(node, reinterpret_cast<const xmlChar*>(name)) : nullptr;
    if (!raw)
    {
        return {};
    }
    std::string result(reinterpret_cast<const char*>(raw));
    xmlFree(raw);
    return result;
}
inline diagnostic problem(
    validation_layer layer, std::string rule, const xmlNode* node, std::string message)
{
    auto*       raw      = node ? xmlGetNodePath(node) : nullptr;
    std::string location = raw ? reinterpret_cast<const char*>(raw) : "";
    xmlFree(raw);
    return {layer,
        std::move(rule),
        std::move(location),
        std::move(message),
        node ? xmlGetLineNo(node) : 0};
}
struct doc_deleter
{
    void operator()(xmlDoc* doc) const { xmlFreeDoc(doc); }
};
struct state
{
    std::unique_ptr<xmlDoc, doc_deleter>  xml_;
    read_options                          options_;
    std::map<std::string, const xmlNode*> ids_;
    std::vector<const xmlNode*>           nodes_;
    std::vector<diagnostic>               reference_errors_;
};
/// Parses @p xml without network, external entities or DTDs; throws invalid_argument.
std::unique_ptr<xmlDoc, doc_deleter> parse_xml(std::string_view xml, std::size_t max_bytes);
/// One calendar per FpML business center code; several form a calendar_sequence.
ptr_const<calendar> business_centers_calendar(const std::vector<std::string>& codes,
    const std::map<std::string, ptr_const<calendar>>&                         calendars);
/// The shift of an FpML Offset; throws for units or dayTypes FpML forbids.
tenor offset_tenor(const date_offset& offset);
/// xs:int content, with an optional leading '+'.
int integer(const xmlNode* node);
/// ISO civil date content without a timezone.
date           date_value(const xmlNode* node);
const xmlNode* resolve(
    const state& state, const xmlNode* reference, std::string_view expected = {});
std::vector<swap_leg> read_legs(const state& state);
std::vector<date>     implied_grid(const state& state, const xmlNode* stream);
void                  business_rules(const state& state, validation_report& report);
}  // namespace datetime::fpml::detail

#endif  // DATETIME_SRC_FPML_DETAIL_H
