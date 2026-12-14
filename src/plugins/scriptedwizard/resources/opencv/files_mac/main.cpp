#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/highgui.hpp>
#include <iostream>
#include <string>

int main()
{
    cv::Mat img(200, 400, CV_8UC3, cv::Scalar(40, 40, 40));
    cv::circle(img, cv::Point(200, 100), 60, cv::Scalar(0, 255, 0), 2);
    cv::putText(img, std::string("Code::Blocks + OpenCV ") + CV_VERSION, cv::Point(20, 180),
                cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(255, 255, 255));
    cv::namedWindow("OpenCV sample", cv::WINDOW_AUTOSIZE);
    cv::imshow("OpenCV sample", img);
    std::cout << "OpenCV " << CV_VERSION << " — press a key in the image window.\n";
    cv::waitKey(0);
    return 0;
}