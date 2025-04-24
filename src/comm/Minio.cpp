#include <aws/core/auth/AWSCredentialsProvider.h>
#include "../../include/comm/Minio.h"
#include <boost/log/trivial.hpp>
#include <aws/s3/model/PutObjectRequest.h>
#include <aws/s3/model/GetObjectRequest.h>
#include <aws/s3/model/DeleteObjectRequest.h>
#include <aws/s3/model/ListObjectsRequest.h>
#include <cmath>

// INFO Not sure if I needed to change that.
char MinioTAG[] = "MinioClient";

FMI::Comm::Minio::Minio(std::map<std::string, std::string> params, std::map<std::string, std::string> model_params) : ClientServer(params) {
    if (instances == 0) {
        // Only one call allowed (https://github.com/aws/aws-sdk-cpp/issues/456), give possible multiple clients control over initialization
        Aws::InitAPI(options);
    }
    instances++;
    bucket_name = params["bucket_name"];
    std::string hostname = params["host"];
    auto port = std::stoi(params["port"]);

    Aws::Client::ClientConfiguration config;
    config.scheme = Aws::Http::Scheme::HTTP;  // MinIO uses HTTP by default unless configured otherwise
    config.endpointOverride = hostname + ":" + std::to_string(port);  // Set MinIO endpoint
    config.verifySSL = false;  // MinIO does not use SSL by default
    config.region = params["s3_region"];
	// According to ChatGPT this is no longer needed and was necessary in v1.8
    // config.useVirtualAddressing = false;  // MinIO does not support virtual-hosted-style URLs


    bandwidth = std::stod(model_params["bandwidth"]);
    overhead = std::stod(model_params["overhead"]);
    transfer_price = std::stod(model_params["transfer_price"]);
    download_price = std::stod(model_params["download_price"]);
    upload_price = std::stod(model_params["upload_price"]);

    auto credentialsProvider = Aws::MakeShared<Aws::Auth::EnvironmentAWSCredentialsProvider>(MinioTAG);
    client = Aws::MakeUnique<Aws::S3::S3Client>(MinioTAG, credentialsProvider, config);
}

FMI::Comm::Minio::~Minio() {
    instances--;
    if (instances == 0) {
        Aws::ShutdownAPI(options);
    }
}

bool FMI::Comm::Minio::download_object(channel_data buf, std::string name) {
    Aws::S3::Model::GetObjectRequest request;
    request.WithBucket(bucket_name).WithKey(name);
    auto outcome = client->GetObject(request);
    if (outcome.IsSuccess()) {
        auto& s = outcome.GetResult().GetBody();
        s.read(buf.buf, buf.len);
        return true;
    } else {
        return false;
    }
}

void FMI::Comm::Minio::upload_object(channel_data buf, std::string name) {
    Aws::S3::Model::PutObjectRequest request;
    request.WithBucket(bucket_name).WithKey(name);

    const std::shared_ptr<Aws::IOStream> data = Aws::MakeShared<boost::interprocess::bufferstream>(MinioTAG, buf.buf, buf.len);

    request.SetBody(data);
    auto outcome = client->PutObject(request);
    if (!outcome.IsSuccess()) {
        BOOST_LOG_TRIVIAL(error) << "Error when uploading to S3: " << outcome.GetError();
    }
}

void FMI::Comm::Minio::delete_object(std::string name) {
    Aws::S3::Model::DeleteObjectRequest request;
    request.WithBucket(bucket_name).WithKey(name);
    auto outcome = client->DeleteObject(request);
    if (!outcome.IsSuccess()) {
        BOOST_LOG_TRIVIAL(error) << "Error when deleting from S3: " << outcome.GetError();
    }
}

std::vector<std::string> FMI::Comm::Minio::get_object_names() {
    std::vector<std::string> object_names;
    Aws::S3::Model::ListObjectsRequest request;
    request.WithBucket(bucket_name);
    auto outcome = client->ListObjects(request);
    if (outcome.IsSuccess()) {
        auto objects = outcome.GetResult().GetContents();
        for (auto& object : objects) {
            object_names.push_back(object.GetKey());
        }
    } else {
        BOOST_LOG_TRIVIAL(error) << "Error when listing objects from S3: " << outcome.GetError();
    }
    return object_names;
}

double FMI::Comm::Minio::get_latency(Utils::peer_num producer, Utils::peer_num consumer, std::size_t size_in_bytes) {
    double fixed_overhead = overhead;
    double waiting_time = (double) timeout / 2.;
    double comm_overhead = fixed_overhead + waiting_time;
    double agg_bandwidth = producer * consumer * bandwidth;
    double trans_time = producer * consumer * ((double) size_in_bytes / 1000000.) / agg_bandwidth;
    return log2(producer + consumer) * comm_overhead + trans_time;
}

double FMI::Comm::Minio::get_price(Utils::peer_num producer, Utils::peer_num consumer, std::size_t size_in_bytes) {
    double upload_costs = producer * upload_price + producer * ((double) size_in_bytes / 1000000000.) * transfer_price;
    double expected_polls = (max_timeout / timeout) / 2;
    double download_costs = producer * consumer * expected_polls * download_price + producer * consumer * ((double) size_in_bytes / 1000000000.) * transfer_price;
    return upload_costs + download_costs;
}

