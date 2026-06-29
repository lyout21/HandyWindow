#pragma once

#ifndef NOMINMAX
    #define NOMINMAX
#endif

#include <windows.h>

#include <functional>

namespace HandyWindow::Internal
{
    /**
     * @brief 通过 SetWindowLongPtr(GWLP_WNDPROC) 替换原生窗口过程,
     *        将消息分发到回调,同时提供调用原始过程的能力。
     */
    class Win32WindowHook
    {
    public:
        using Callback = std::function<LRESULT(HWND, UINT, WPARAM, LPARAM, bool &)>;

        enum class NonClientCalculationMode
        {
            ForwardToOriginal,
            DispatchToCallback,
        };

        /**
         * @brief 默认构造,不安装钩子。
         */
        Win32WindowHook() = default;

        /**
         * @brief 析构,确保钩子已被卸载。
         */
        ~Win32WindowHook();

        /**
         * @brief 在指定窗口上安装钩子,将消息分发到给定回调。
         * @param window 目标原生窗口句柄。
         * @param callback 消息处理回调。
         * @param non_client_calculation_mode WM_NCCALCSIZE 处理方式。
         * @return 安装成功返回 true,失败返回 false。
         */
        bool install(HWND window, Callback callback, NonClientCalculationMode non_client_calculation_mode = NonClientCalculationMode::ForwardToOriginal);

        /**
         * @brief 卸载钩子并恢复原始窗口过程。
         */
        void uninstall();

        /**
         * @brief 判断当前是否已安装钩子。
         * @return 已安装返回 true,否则返回 false。
         */
        bool isInstalled() const;

        /**
         * @brief 返回钩子绑定的原生窗口句柄。
         * @return 原生窗口句柄,未安装时为 nullptr。
         */
        HWND window() const;

        /**
         * @brief 调用替换前的原始窗口过程,转发指定消息。
         * @param message 消息号。
         * @param w_param WPARAM。
         * @param l_param LPARAM。
         * @return 原过程的返回值。
         */
        LRESULT callOriginal(UINT message, WPARAM w_param, LPARAM l_param) const;

    private:
        /**
         * @brief 全局窗口过程,根据 HWND 查找对应的钩子并分发消息。
         * @param window 消息所属窗口。
         * @param message 消息号。
         * @param w_param WPARAM。
         * @param l_param LPARAM。
         * @return 消息处理结果。
         */
        static LRESULT CALLBACK windowProcedure(HWND window, UINT message, WPARAM w_param, LPARAM l_param);

        HWND window_ = nullptr;
        WNDPROC original_procedure_ = nullptr;
        Callback callback_;
        NonClientCalculationMode non_client_calculation_mode_ = NonClientCalculationMode::ForwardToOriginal;
    };
}// namespace HandyWindow::Internal
