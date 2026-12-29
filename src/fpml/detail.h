// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SRC_FPML_DETAIL_H
#define DATETIME_SRC_FPML_DETAIL_H
#include "calendar/calendar.h"
#include "common/datetime_macros.h"
#include "date.h"
#include "fpml/conventions.h"
#include "tenor/tenor.h"

#include <libxml/parser.h>
#include <libxml/tree.h>

#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace datetime::fpml::detail
{
inline constexpr std::string_view confirmation_namespace =
    "http://www.fpml.org/FpML-5/confirmation";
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
struct doc_deleter
{
    void operator()(xmlDoc* doc) const { xmlFreeDoc(doc); }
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
date date_value(const xmlNode* node);
}  // namespace datetime::fpml::detail

#endif  // DATETIME_SRC_FPML_DETAIL_H
