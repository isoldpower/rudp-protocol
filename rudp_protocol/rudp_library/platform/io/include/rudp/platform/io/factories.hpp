#pragma once

#include <format>
#include <iostream>
#include <rudp/common/endpoint.hpp>
#include <rudp/platform/io/link_poller.hpp>
#include <rudp/platform/io/network_link.hpp>

namespace rudp::platform::io {

    namespace detail {
        std::unique_ptr<NetworkLink> __make_udp_link_unsafe(
           const common::IPEndpoint& local_endpoint
        );

        std::unique_ptr<NetworkLink> __make_raw_link_unsafe(
           const common::IPEndpoint& local_endpoint
        );

        std::unique_ptr<LinkPoller> __make_poller_unsafe();
    }  // namespace detail

    inline std::unique_ptr<NetworkLink> make_udp_link(
       const common::IPEndpoint& local_endpoint
    ) {
        try {
            return detail::__make_udp_link_unsafe(local_endpoint);
        } catch (const std::exception& creation_error) {
            std::cerr << std::format(
               "Error while creating UDP: {}\n",
               creation_error.what()
            );

            return nullptr;
        } catch (...) {
            std::cerr << "Unknown error occured while creating UDP link\n";

            return nullptr;
        }
    }

    inline std::unique_ptr<NetworkLink> make_raw_link(
       const common::IPEndpoint& local_endpoint
    ) {
        try {
            return detail::__make_raw_link_unsafe(local_endpoint);
        } catch (const std::exception& creation_error) {
            std::cerr << std::format(
               "Error while creating raw IP socket link: {}\n",
               creation_error.what()
            );

            return nullptr;
        } catch (...) {
            std::cerr << "Unknown error occured while creating raw IP link\n";

            return nullptr;
        }
    }

    inline std::unique_ptr<LinkPoller> make_link_poller() {
        try {
            return detail::__make_poller_unsafe();
        } catch (const std::exception& creation_error) {
            std::cerr << std::format(
               "Error while creating env-based link poller: {}\n",
               creation_error.what()
            );

            return nullptr;
        } catch (...) {
            std::cerr << "Unknown error occured while creating link poller\n";

            return nullptr;
        }
    }
}  // namespace rudp::platform::io
